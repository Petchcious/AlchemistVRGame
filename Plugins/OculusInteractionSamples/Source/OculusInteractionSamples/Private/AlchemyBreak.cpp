#include "AlchemyBreak.h"

#include "AlchemyWall.h"
#include "FireSentry.h"
#include "PillarBurst.h"
#include "IsdkSamplePawnClass.h"
#include "WallSpike.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float FlashTime = .4f;
constexpr float MarkTime = 5.f;
}

AAlchemyBreak::AAlchemyBreak()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Surface")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Arc(TEXT("/Game/Gloves/M_WallArc.M_WallArc"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(
      TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Stone(TEXT("/Game/Gloves/S_WallRise.S_WallRise"));
  static ConstructorHelpers::FObjectFinder<USoundAttenuation> Near(TEXT("/Game/Gloves/ATT_WallRise.ATT_WallRise"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rock(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  StoneMaterial = Rock.Object;
  CrackMesh = Cube.Object;
  CrackBase = Plain.Object;
  Sound = Stone.Object;
  Attenuation = Near.Object;
  Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
  Flash->SetupAttachment(GetRootComponent());
  Flash->SetStaticMesh(Plane.Object);
  Flash->SetMaterial(0, Arc.Object);
  Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Flash->SetCastShadow(false);
  Flash->SetRelativeLocation(FVector(0, 0, 1.2));
  Flash->SetRelativeScale3D(FVector(.9));
  Cracks = CreateDefaultSubobject<USceneComponent>(TEXT("Cracks"));
  Cracks->SetupAttachment(GetRootComponent());
}

AAlchemyBreak* AAlchemyBreak::Break(AActor& Caster, const FHitResult& Hit, FVector Punch)
{
  auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
  if (Wall && Wall->PendingPunch.IsValid()) return nullptr;
  FActorSpawnParameters Params;
  Params.Owner = &Caster;
  auto* Effect = Caster.GetWorld()->SpawnActor<AAlchemyBreak>(Hit.ImpactPoint,
      FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator(), Params);
  // Push the rubble away from the hand instead of into the player's face.
  FHitResult Away = Hit;
  Away.ImpactNormal = -Hit.ImpactNormal;
  auto* Spike = Cast<AWallSpike>(Hit.GetActor());
  const bool Directed = Effect && Wall && !Wall->IsPlatform() && !Punch.IsNearlyZero();
  const bool Counter = Directed || (Effect && Wall && Wall->CanCounter(&Caster));
  if (Directed)
  {
    // Hold only this slab. Hand tracking, the HMD and the rest of the world keep ticking.
    Effect->bPunched = true;
    Effect->Strength = FMath::SmoothStep(85.f,320.f,float(Punch.Size()));
    Effect->HitStop = FMath::Lerp(.045f,.085f,Effect->Strength);
    Effect->HeldWall = Wall;
    Effect->HeldLaunch = Punch.GetSafeNormal()*(1400.+800.*Effect->Strength);
    Wall->PendingPunch = Effect;
  }
  else if (Wall)
  {
    FVector Launch = FVector::ZeroVector;
    if (Counter)
    {
      Launch = (Wall->CounterTarget()-Hit.ImpactPoint).GetSafeNormal()*1600.;
      Effect->FireStones(Hit.ImpactPoint,Launch);
    }
    Wall->Shatter(Away,Launch);
  }
  else if (Spike)
  {
    Spike->Shatter(Away);
  }
  if (Effect)
  {
    const bool bScenery = !Wall && !Spike;
    Effect->FlashFX = Effect->Flash->CreateDynamicMaterialInstance(0);
    if (Directed && Effect->FlashFX)
      Effect->FlashFX->SetScalarParameterValue(TEXT("Progress"),.34f);
    if (bScenery)
    {
      Effect->MarkSurface(Hit);
    }
    Effect->SetLifeSpan(bScenery ? MarkTime : (Counter ? 1.f : FlashTime));
    if (Effect->Sound)
    {
      UGameplayStatics::PlaySoundAtLocation(Effect, Effect->Sound, Hit.ImpactPoint, FRotator::ZeroRotator,
          Directed ? .55f : (bScenery ? .7f : 1.f), Directed ? .78f : (bScenery ? 1.5f : 1.25f),
          0.f, Effect->Attenuation);
    }
  }
  return Effect;
}

void AAlchemyBreak::MarkSurface(const FHitResult& Hit)
{
  auto* Dark = UMaterialInstanceDynamic::Create(CrackBase, this);
  Dark->SetVectorParameterValue(TEXT("Color"), FLinearColor(.004f, .004f, .005f));
  constexpr int32 Rays = 7;
  for (int32 Ray = 0; Ray < Rays; ++Ray)
  {
    // Each crack is three shrinking pieces that bend a little.
    double Angle = 360. / Rays * Ray + FMath::FRandRange(-16., 16.);
    FVector From = FVector::ZeroVector;
    for (int32 Piece = 0; Piece < 3; ++Piece)
    {
      const double Length = FMath::FRandRange(7., 12.) * (1. - Piece * .22);
      const FVector To = From + FRotator(0, Angle, 0).Vector() * Length;
      auto* Crack = NewObject<UStaticMeshComponent>(this);
      Crack->SetupAttachment(Cracks);
      Crack->SetStaticMesh(CrackMesh);
      Crack->SetMaterial(0, Dark);
      Crack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Crack->SetCastShadow(false);
      Crack->SetRelativeLocationAndRotation((From + To) * .5, FRotator(0, Angle, 0));
      Crack->SetRelativeScale3D(FVector((Length + .5) * .01, .013 - Piece * .004, .008));
      Crack->RegisterComponent();
      From = To;
      Angle += FMath::FRandRange(-38., 38.);
    }
  }
  if (AActor* Debris = AAlchemyWall::CreateDebris(*GetWorld(), Hit.ImpactPoint))
  {
    for (int32 Index = 0; Index < 9; ++Index)
    {
      const FVector Offset(FMath::FRandRange(-13., 13.), FMath::FRandRange(-13., 13.), 7.);
      AAlchemyWall::ThrowFragment(*Debris, Hit, FMath::VRand().ToOrientationQuat(),
          GetActorTransform().TransformPosition(Offset), FVector(.09), false);
    }
  }
}

void AAlchemyBreak::Impact(FVector Point, FVector Direction, bool bEnemy)
{
  if (auto* Burst = GetWorld()->SpawnActor<APillarBurst>(Point,Direction.Rotation()))
    Burst->Impact(Point,Direction,Strength,bEnemy);
}

void AAlchemyBreak::FireStones(FVector Origin, FVector Launch)
{
  const FRotationMatrix Frame(Launch.Rotation());
  const int32 Radius = bPunched ? 3 : 2;
  for (int32 I=-Radius; I<=Radius; ++I)
  {
    auto* Rock = NewObject<UStaticMeshComponent>(this);
    Rock->SetupAttachment(GetRootComponent());
    Rock->SetStaticMesh(CrackMesh);
    Rock->SetMaterial(0,StoneMaterial);
    Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rock->RegisterComponent();
    const FVector Offset = Frame.GetUnitAxis(EAxis::Y)*I*9. + Frame.GetUnitAxis(EAxis::Z)*(I%2)*8.;
    const double Size = I==0 && bPunched ? 1.35+.45*Strength : 1.;
    Rock->SetWorldTransform(FTransform(Frame.Rotator(),Origin+Offset,FVector(.25,.13,.14)*Size));
    Stones.Add(Rock);
    const FVector Axis = (Launch.GetSafeNormal()+Offset*(bPunched ? .005 : .001)).GetSafeNormal();
    Velocities.Add(Axis*Launch.Size()*(1.-.035*FMath::Abs(I)));
  }
}

void AAlchemyBreak::AdvanceStones(float Dt)
{
  FCollisionQueryParams Query(SCENE_QUERY_STAT(CounterStone),false,GetOwner());
  for (int32 I=Stones.Num()-1; I>=0; --I)
  {
    auto* Rock = Stones[I].Get();
    const FVector Start = Rock->GetComponentLocation();
    const FVector End = Start+Velocities[I]*Dt;
    FHitResult Hit;
    if (!GetWorld()->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_Visibility,
          FCollisionShape::MakeSphere(6.f),Query))
    {
      Rock->SetWorldLocation(End);
      Rock->AddLocalRotation(FRotator(460.*Dt,0,230.*Dt));
      continue;
    }
    if (auto* Enemy = Cast<AFireSentry>(Hit.GetActor()); Enemy && !Enemy->IsDefeated())
    {
      if (bPunched) Impact(Hit.ImpactPoint,Velocities[I].GetSafeNormal(),true);
      Enemy->KnockAway(Velocities[I],bPunched ? AFireSentry::ELaunch::Punch : AFireSentry::ELaunch::Wall);
      if (auto* Player = Cast<AIsdkSamplePawnClass>(GetOwner())) Player->OnCounterHit();
      for (auto& Part : Stones) Part->DestroyComponent();
      Stones.Reset();
      Velocities.Reset();
      return;
    }
    Rock->DestroyComponent();
    Stones.RemoveAtSwap(I);
    Velocities.RemoveAtSwap(I);
  }
}

void AAlchemyBreak::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  if (HitStop>0.f)
  {
    auto* Wall = HeldWall.Get();
    if (!Wall)
    {
      Destroy();
      return;
    }
    // Preserve the fraction of the frame after release, never the held travel time.
    const float Held = FMath::Min(HitStop,DeltaSeconds);
    HitStop -= Held;
    if (HitStop>0.f) return;
    DeltaSeconds -= Held;
    FHitResult Fracture;
    Fracture.ImpactPoint = GetActorLocation();
    Fracture.ImpactNormal = HeldLaunch.GetSafeNormal();
    Wall->PendingPunch.Reset();
    Wall->Shatter(Fracture,HeldLaunch);
    HeldWall.Reset();
    Impact(Fracture.ImpactPoint,Fracture.ImpactNormal,false);
    FireStones(Fracture.ImpactPoint,HeldLaunch);
  }
  Age += DeltaSeconds;
  if (DeltaSeconds>0.f && !Stones.IsEmpty()) AdvanceStones(DeltaSeconds);
  if (FlashFX)
  {
    FlashFX->SetScalarParameterValue(TEXT("Progress"), .34f + .66f * FMath::SmoothStep(0.f, FlashTime, Age));
  }
  if (Age >= FlashTime)
  {
    Flash->SetVisibility(false);
  }
  const float Fade = FMath::Clamp((MarkTime - Age) / .7f, .01f, 1.f);
  if (Fade < 1.f)
  {
    Cracks->SetRelativeScale3D(FVector(Fade));
  }
}
