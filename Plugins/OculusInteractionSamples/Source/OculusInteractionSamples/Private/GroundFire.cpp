#include "GroundFire.h"

#include "AlchemyWall.h"
#include "SnapFireball.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float FireLightPeak = 9500.f;  // The room stays darker than the fire, or the fire looks pale.

struct FFlameSheet
{
  // Toward the viewer, to the side, and scale. Centimetres at power 1.
  float Front, Side, Scale;
};
// A big blast behind the body and a low one in front, so the body stands inside the fire.
constexpr FFlameSheet FlameSheets[] = {{-30.f, 0.f, 1.f}, {42.f, 22.f, .46f}};
constexpr float SheetHeight = 480.f, SheetWidth = 520.f;  // As drawn by M_GroundFire.

// Deals all looks in random order before any comes back.
int32 DealLook()
{
  static TArray<int32> Deck;
  static int32 Last = INDEX_NONE;
  if (Deck.IsEmpty())
  {
    for (int32 Index = 0; Index < AGroundFire::Looks; ++Index) Deck.Insert(Index, FMath::RandRange(0, Deck.Num()));
    if (Deck.Last() == Last) Deck.Swap(0, Deck.Num() - 1);
  }
  Last = Deck.Pop();
  return Last;
}
}

AGroundFire::AGroundFire()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fire(TEXT("/Game/Gloves/M_GroundFire.M_GroundFire"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Puff(TEXT("/Game/Gloves/M_SoftPuff.M_SoftPuff"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Jet(TEXT("/Game/Gloves/FireSFX/S_FireJetRoarLoop.S_FireJetRoarLoop"));
  SmokeMaterial = Puff.Object;
  RoarSound = Jet.Object;
  for (int32 Index = 0; Index < UE_ARRAY_COUNT(FlameSheets); ++Index)
  {
    auto* Flame = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Flame%d"), Index));
    Flame->SetupAttachment(GetRootComponent());
    Flame->SetStaticMesh(Plane.Object);
    Flame->SetMaterial(0, Fire.Object);
    Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flame->SetCastShadow(false);
    Flame->SetTranslucentSortPriority(Index ? 4 : 2);
    Flames.Add(Flame);
  }
  Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
  Glow->SetupAttachment(GetRootComponent());
  Glow->SetMobility(EComponentMobility::Movable);
  Glow->SetCastShadows(false);
  Glow->SetIntensityUnits(ELightUnits::Lumens);
  Glow->SetIntensity(0.f);
}

AGroundFire* AGroundFire::Raise(UWorld& World, const FVector& Body, const FVector& Feet, float Power, bool bIce)
{
  FHitResult Floor;
  const bool bFloor = World.LineTraceSingleByObjectType(Floor, Body, Body - FVector::UpVector * 360.,
      FCollisionObjectQueryParams(ECC_WorldStatic)) && Floor.ImpactNormal.Z >= .72 && !Cast<AAlchemyWall>(Floor.GetActor());
  const FVector Base = bFloor ? FVector(Floor.ImpactPoint) : Feet;
  // Quick snaps on one enemy must not pile up layers of transparent flames.
  float Heap = 0.f;
  for (TActorIterator<AGroundFire> It(&World); It; ++It)
  {
    if (FVector::Distance(It->GetActorLocation(), Base) < 70.)
    {
      if (It->Age < BurnSeconds * .7f) Heap = FMath::Max(Heap, FMath::Min(1.f, .7f + .3f * It->Heap));
      It->Destroy();
    }
  }
  auto* Fire = World.SpawnActor<AGroundFire>(Base, FRotator::ZeroRotator);
  if (Fire)
  {
    Fire->Start(Power, bIce, Heap);
    ABlastCloud::MarkFloor(World, Base, 270.f * Power, bIce);
  }
  return Fire;
}

void AGroundFire::Start(float InPower, bool bInIce, float InHeap)
{
  Power = InPower;
  Heap = InHeap;
  Look = DealLook();
  SetLifeSpan(BurnSeconds + 1.6f);
  for (int32 Index = 0; Index < Flames.Num(); ++Index)
  {
    if (auto* Paint = Flames[Index]->CreateDynamicMaterialInstance(0))
    {
      Paint->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds() + Index * .06f);
      Paint->SetScalarParameterValue(TEXT("Life"), BurnSeconds - Index * .7f);
      Paint->SetScalarParameterValue(TEXT("Ice"), bInIce ? 1.f : 0.f);
      Paint->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
      Paint->SetScalarParameterValue(TEXT("Kind"), (Look + Index * 2) % Looks);
      Paint->SetScalarParameterValue(TEXT("Heap"), Index ? 0.f : Heap);
    }
  }
  Smoke.Init(*this, Flames[0]->GetStaticMesh(), SmokeMaterial, 16);
  Glow->SetLightColor(bInIce ? FLinearColor(.12f, .5f, 1.f) : FLinearColor(1.f, .17f, .012f));
  Glow->SetAttenuationRadius(760.f * Power);
  if (auto* Roar = UGameplayStatics::SpawnSoundAttached(RoarSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
      EAttachLocation::KeepRelativeOffset, true, .5f, FMath::FRandRange(.94f, 1.08f)))
  {
    Roar->FadeOut(BurnSeconds, 0.f);
  }
  Tick(0.f);
}

void AGroundFire::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  Age += DeltaSeconds;
  const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
  const FVector Base = GetActorLocation();
  const FVector Eye = Camera ? Camera->GetCameraLocation() : Base + FVector(600, 0, 160);
  const FVector Facing = (Eye - Base).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
  const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
  const bool bBurning = Age < BurnSeconds;
  // Never closer than halfway to the eye, so a point-blank hit does not fill the headset.
  const double Room = FVector::Dist2D(Eye, Base) * .5;
  for (int32 Index = 0; Index < Flames.Num(); ++Index)
  {
    const FFlameSheet& Sheet = FlameSheets[Index];
    Flames[Index]->SetVisibility(bBurning);
    Flames[Index]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(FVector::UpVector, Facing).ToQuat(),
        Base + Facing * FMath::Min<double>(Sheet.Front, Room) + Side * Sheet.Side + FVector::UpVector * (SheetHeight * Sheet.Scale * Power * .5),
        FVector(SheetHeight * Sheet.Scale * Power * .01, SheetWidth * Sheet.Scale * Power * .01, 1.)));
  }
  // One smooth rise and fall with a slight waver. No strobing.
  const float Level = FMath::SmoothStep(0.f, .07f, Age + .02f) * (1.f - .45f * FMath::SmoothStep(.15f, .5f, Age)) *
      (1.f - FMath::SmoothStep(1.1f, BurnSeconds * .85f, Age));
  // Behind the body, so it stands dark against the fire.
  Glow->SetWorldLocation(Base - Facing * 85. + FVector::UpVector * 75.);
  Glow->SetIntensity(FireLightPeak * FMath::Min(Power, 1.2f) * Level * (.88f + .12f * FMath::Sin(Age * 13.f + Look)));
  Glow->SetVisibility(bBurning);
  if (!bSmoked && Age >= .9f)
  {
    bSmoked = true;
    for (int32 Index = 0; Index < 16; ++Index)
    {
      const FVector Out = FRotator(0, Index * 22.5 + FMath::FRandRange(-7., 7.), 0).Vector();
      const float Shade = FMath::FRandRange(.26f, .4f);
      FSoftPuffs::FPuff Puff;
      Puff.Location = Base + Out * 95. * Power + FVector::UpVector * 20.;
      Puff.Velocity = Out * FMath::FRandRange(48.f, 70.f) + FVector::UpVector * FMath::FRandRange(6.f, 16.f);
      Puff.Life = FMath::FRandRange(2.4f, 3.5f);
      Puff.StartSize = 60.f * Power;
      Puff.EndSize = 150.f * Power;
      Puff.Opacity = .95f;
      Smoke.Emit(Puff, FLinearColor(Shade, Shade * .95f, Shade * .9f));
    }
  }
  Smoke.Update(DeltaSeconds, Eye);
}
