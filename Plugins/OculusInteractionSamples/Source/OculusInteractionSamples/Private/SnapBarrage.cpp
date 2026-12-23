#include "SnapBarrage.h"

#include "FireSentry.h"
#include "InventoryItemActor.h"
#include "WallSpike.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

bool FMarkQueue::IsTarget(const AActor* Actor)
{
  if (!IsValid(Actor))
  {
    return false;
  }
  if (const auto* Enemy = Cast<AFireSentry>(Actor))
  {
    return !Enemy->IsDefeated();
  }
  if (const auto* Item = Cast<AInventoryItemActor>(Actor))
  {
    return Item->IsLooseExplosive();
  }
  const auto* Spike = Cast<AWallSpike>(Actor);
  return Spike && Spike->IsSolid();
}

bool FMarkQueue::Locate(const FBarrageMark& Mark, FVector& OutPoint)
{
  const AActor* Actor = Mark.Actor.Get();
  if (!IsTarget(Actor))
  {
    return false;
  }
  // Lumps roll, so their offset stays upright. It keeps shots from scraping the floor.
  OutPoint = Actor->IsA<AInventoryItemActor>() ? Actor->GetActorLocation() + Mark.LocalOffset
                                               : Actor->GetActorTransform().TransformPosition(Mark.LocalOffset);
  return true;
}

bool FMarkQueue::Track(AActor* Target, const FVector& Point, float DeltaSeconds)
{
  if (Target != Current.Get())
  {
    Current = Target;
    AimTime = 0.f;
  }
  if (!Target)
  {
    return false;
  }
  AimTime += DeltaSeconds;
  int32 Existing = 0;
  for (const FBarrageMark& Mark : Marks)
  {
    Existing += Mark.Actor.Get() == Target;
  }
  const bool bEnemy = Target->IsA<AFireSentry>();
  if (Marks.Num() >= MaxMarks || (Existing && !bEnemy) || AimTime < (Existing ? StackInterval : Dwell))
  {
    return false;
  }
  AimTime = 0.f;
  TimeLeft = Lifetime;
  FBarrageMark Mark;
  Mark.Actor = Target;
  if (bEnemy)
  {
    // Spread over the chest, inside the hit capsule, so every mark can be counted.
    static const FVector Spots[MaxMarks] = {FVector(0, 0, -12), FVector(0, 17, 8), FVector(0, -17, 8),
        FVector(0, 15, -36), FVector(0, -15, -36)};
    for (const FVector& Spot : Spots)
    {
      const bool bUsed = Marks.ContainsByPredicate([&](const FBarrageMark& Other)
      {
        return Other.Actor.Get() == Target && Other.LocalOffset.Equals(Spot);
      });
      if (!bUsed)
      {
        Mark.LocalOffset = Spot;
        break;
      }
    }
  }
  else if (Target->IsA<AInventoryItemActor>())
  {
    Mark.LocalOffset = FVector(0, 0, 5);
  }
  else
  {
    Mark.LocalOffset = Target->GetActorTransform().InverseTransformPosition(Point);
  }
  Marks.Add(Mark);
  return true;
}

void FMarkQueue::Update(float DeltaSeconds)
{
  Marks.RemoveAll([](const FBarrageMark& Mark) { return !IsTarget(Mark.Actor.Get()); });
  TimeLeft = FMath::Max(0.f, TimeLeft - DeltaSeconds);
  if (TimeLeft <= 0.f)
  {
    Marks.Reset();
  }
}

bool FMarkQueue::Pop(FBarrageMark& OutMark)
{
  Update(0.f);
  if (Marks.IsEmpty())
  {
    return false;
  }
  OutMark = Marks[0];
  Marks.RemoveAt(0);
  TimeLeft = Lifetime;
  return true;
}

TArray<FBarrageMark> FMarkQueue::PopAll()
{
  Update(0.f);
  return MoveTemp(Marks);
}

void FMarkQueue::Clear()
{
  *this = {};
}

USnapBarrage::USnapBarrage()
{
  PrimaryComponentTick.bCanEverTick = false;
  static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Gold(TEXT("/Game/Gloves/M_GoldFilament.M_GoldFilament"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Circle(TEXT("/Game/Inventory/MI_CircleFire.MI_CircleFire"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Chime(TEXT("/Game/Inventory/S_CircleEquip.S_CircleEquip"));
  Plane = PlaneAsset.Object;
  BeamMaterial = Gold.Object;
  CircleMaterial = Circle.Object;
  LockSound = Chime.Object;
}

void USnapBarrage::Clear()
{
  Marks.Clear();
  StopAiming();
}

void USnapBarrage::StopAiming()
{
  Hands[0].Pose.Reset();
  Hands[1].Pose.Reset();
}

void USnapBarrage::UpdateHand(int32 Hand, bool bCanPoint, FVector4 Fingers, FVector Base, FVector Tip, float DeltaSeconds)
{
  FHand& State = Hands[Hand & 1];
  const FVector Raw = (Tip - Base).GetSafeNormal();
  const bool bUsable = bCanPoint && !Raw.IsZero() && !Raw.ContainsNaN();
  const bool bWasPointing = State.Pose.IsPointing();
  State.Pose.Update(DeltaSeconds, bUsable, Fingers.X, Fingers.Y, Fingers.Z, Fingers.W);
  if (bUsable)
  {
    State.Tip = Tip;
    // Joint noise is far larger at ten metres than at the fingertip.
    State.Direction = bWasPointing
        ? FMath::Lerp(State.Direction, Raw, 1. - FMath::Exp(-14. * DeltaSeconds)).GetSafeNormal(UE_SMALL_NUMBER, Raw) : Raw;
  }
  if (State.Pose.IsPointing())
  {
    LastHand = Hand & 1;
  }
}

AActor* USnapBarrage::FindTarget(const FVector& Eye, const FVector& Tip, const FVector& Direction, FVector& OutPoint) const
{
  double Best = FMath::Cos(FMath::DegreesToRadians(AssistDegrees));
  AActor* Found = nullptr;
  const auto Consider = [&](AActor* Actor, const FVector& Low, const FVector& High)
  {
    if (!FMarkQueue::IsTarget(Actor))
    {
      return;
    }
    // Aim at the closest part of the body, not only its middle.
    FVector Point, OnRay;
    FMath::SegmentDistToSegmentSafe(Low, High, Tip, Tip + Direction * Range, Point, OnRay);
    const double Facing = FVector::DotProduct((Point - Tip).GetSafeNormal(), Direction);
    if (Facing < Best || FVector::Distance(Tip, Point) > Range)
    {
      return;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarkSight), false, GetOwner());
    Query.AddIgnoredActor(Actor);
    if (!GetWorld()->LineTraceTestByChannel(Eye, Point, ECC_Visibility, Query) &&
        !GetWorld()->LineTraceTestByChannel(Tip, Point, ECC_Visibility, Query))
    {
      Best = Facing;
      Found = Actor;
      OutPoint = Point;
    }
  };
  for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It)
  {
    const FVector Center = It->GetActorLocation();
    Consider(*It, Center - FVector::UpVector * 85., Center + FVector::UpVector * 30.);
  }
  for (TActorIterator<AInventoryItemActor> It(GetWorld()); It; ++It)
  {
    const FVector Lump = It->GetActorLocation() + FVector::UpVector * 5.;
    Consider(*It, Lump, Lump);
  }
  for (TActorIterator<AWallSpike> It(GetWorld()); It; ++It)
  {
    FVector Root, Point;
    if (It->GetAxis(Root, Point))
    {
      Consider(*It, FMath::Lerp(Root, Point, .2), FMath::Lerp(Root, Point, .7));
    }
  }
  return Found;
}

void USnapBarrage::UpdateMarks(FVector Eye, float DeltaSeconds)
{
  Marks.Update(DeltaSeconds);
  // One aim at a time. The hand that pointed last keeps it.
  int32 Aiming = INDEX_NONE;
  for (int32 Hand = 0; Hand < 2; ++Hand)
  {
    if (Hands[Hand].Pose.IsPointing() && (Aiming == INDEX_NONE || Hand == LastHand))
    {
      Aiming = Hand;
    }
  }
  if (Aiming == INDEX_NONE)
  {
    Marks.Track(nullptr, FVector::ZeroVector, DeltaSeconds);
    Draw(Eye, nullptr, Eye);
    return;
  }
  const FHand& Hand = Hands[Aiming];
  FVector End;
  AActor* Target = FindTarget(Eye, Hand.Tip, Hand.Direction, End);
  if (Marks.Track(Target, End, DeltaSeconds))
  {
    const int32 Index = Marks.Get().Num() - 1;
    Pops[Index] = 1.f;
    FVector Where;
    if (FMarkQueue::Locate(Marks.Get()[Index], Where))
    {
      // Near the hand, so distant marks are heard as clearly as close ones.
      UGameplayStatics::PlaySoundAtLocation(this, LockSound, Hand.Tip + (Where - Hand.Tip).GetClampedToMaxSize(80.),
          .55f, 1.f + .08f * Index);
    }
  }
  if (!Target)
  {
    End = Hand.Tip + Hand.Direction * Range;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MarkBeam), false, GetOwner());
    if (GetWorld()->LineTraceSingleByChannel(Hit, Hand.Tip, End, ECC_Visibility, Query))
    {
      End = Hit.ImpactPoint;
    }
  }
  Draw(Eye, &Hand.Tip, End);
}

UStaticMeshComponent* USnapBarrage::AddPlane(UMaterialInterface* Material)
{
  auto* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
  Mesh->SetupAttachment(GetOwner()->GetRootComponent());
  Mesh->SetUsingAbsoluteLocation(true);
  Mesh->SetUsingAbsoluteRotation(true);
  Mesh->SetUsingAbsoluteScale(true);
  Mesh->SetStaticMesh(Plane);
  Mesh->SetMaterial(0, Material);
  Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Mesh->SetCastShadow(false);
  Mesh->SetVisibility(false);
  Mesh->RegisterComponent();
  return Mesh;
}

void USnapBarrage::Draw(const FVector& Eye, const FVector* From, const FVector& To)
{
  if (!Beam && !From && Marks.Get().IsEmpty())
  {
    return;
  }
  if (!Beam)
  {
    Beam = AddPlane(BeamMaterial);
    for (int32 Index = 0; Index < FMarkQueue::MaxMarks; ++Index)
    {
      Circles.Add(AddPlane(CircleMaterial));
      if (auto* Look = Circles.Last()->CreateDynamicMaterialInstance(0))
      {
        Look->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, .42f, .06f));
        Look->SetScalarParameterValue(TEXT("Glow"), 4.f);
      }
    }
  }
  const FVector Delta = From ? To - *From : FVector::ZeroVector;
  Beam->SetVisibility(Delta.Size() > 5.);
  if (Beam->IsVisible())
  {
    const FVector Middle = *From + Delta * .5;
    Beam->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Delta, Eye - Middle).ToQuat(), Middle,
        FVector(Delta.Size() * .01, .03, 1.)));
  }
  const float Now = GetWorld()->GetTimeSeconds();
  for (int32 Index = 0; Index < Circles.Num(); ++Index)
  {
    FVector Point;
    const bool bShow = Marks.Get().IsValidIndex(Index) && FMarkQueue::Locate(Marks.Get()[Index], Point);
    Circles[Index]->SetVisibility(bShow);
    if (!bShow)
    {
      continue;
    }
    const FVector ToEye = Eye - Point;
    const FVector Face = ToEye.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    // Float in front of the body instead of inside it.
    const bool bLump = Marks.Get()[Index].Actor->IsA<AInventoryItemActor>();
    Point += Face * FMath::Min(bLump ? 8. : 34., ToEye.Size() * .5);
    Pops[Index] = FMath::Max(0.f, Pops[Index] - GetWorld()->GetDeltaSeconds() * 5.f);
    // Grows a little with distance, so far marks stay readable.
    const double Size = FMath::Clamp(ToEye.Size() * .03, 12., 26.) * (1. + .8 * Pops[Index]);
    const FQuat Spin(FVector::UpVector, Now * .9 + Index * 1.2);
    Circles[Index]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(Face, FVector::UpVector).ToQuat() * Spin,
        Point, FVector(Size * .01)));
  }
}
