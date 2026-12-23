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
constexpr float FireLightPeak = 15000.f;  // The finisher uses 42000.

struct FFlameSheet
{
  // Toward the viewer, to the side, height, width. Centimetres at power 1.
  float Front, Side, Height, Width;
};
// A tall sheet behind the body and a low one in front, so the body stands inside the fire.
constexpr FFlameSheet FlameSheets[] = {{-26.f, 0.f, 450.f, 380.f}, {38.f, 0.f, 260.f, 310.f}};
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
  for (TActorIterator<AGroundFire> It(&World); It; ++It)
  {
    if (FVector::Distance(It->GetActorLocation(), Base) < 70.)
    {
      It->Destroy();
    }
  }
  auto* Fire = World.SpawnActor<AGroundFire>(Base, FRotator::ZeroRotator);
  if (Fire)
  {
    Fire->Start(Power, bIce);
    ABlastCloud::MarkFloor(World, Base, 270.f * Power, bIce);
  }
  return Fire;
}

void AGroundFire::Start(float InPower, bool bInIce)
{
  Power = InPower;
  SetLifeSpan(3.2f);
  for (int32 Index = 0; Index < Flames.Num(); ++Index)
  {
    if (auto* Look = Flames[Index]->CreateDynamicMaterialInstance(0))
    {
      Look->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds() + Index * .03f);
      Look->SetScalarParameterValue(TEXT("Life"), BurnSeconds - Index * .08f);
      Look->SetScalarParameterValue(TEXT("Ice"), bInIce ? 1.f : 0.f);
      Look->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
    }
  }
  Smoke.Init(*this, Flames[0]->GetStaticMesh(), SmokeMaterial, 16);
  Glow->SetLightColor(bInIce ? FLinearColor(.12f, .5f, 1.f) : FLinearColor(1.f, .17f, .012f));
  Glow->SetAttenuationRadius(620.f * Power);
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
        Base + Facing * FMath::Min<double>(Sheet.Front, Room) + Side * Sheet.Side + FVector::UpVector * (Sheet.Height * Power * .5),
        FVector(Sheet.Height * Power * .01, Sheet.Width * Power * .01, 1.)));
  }
  // One smooth rise and fall with a slight waver. No strobing.
  const float Level = FMath::SmoothStep(0.f, .07f, Age + .02f) * (1.f - FMath::SmoothStep(.4f, BurnSeconds, Age));
  Glow->SetWorldLocation(Base + Facing * 70. + FVector::UpVector * 75.);
  Glow->SetIntensity(FireLightPeak * FMath::Min(Power, 1.2f) * Level * (.94f + .06f * FMath::Sin(Age * 14.f)));
  Glow->SetVisibility(bBurning);
  if (!bSmoked && Age >= .3f)
  {
    bSmoked = true;
    for (int32 Index = 0; Index < 16; ++Index)
    {
      const FVector Out = FRotator(0, Index * 22.5 + FMath::FRandRange(-7., 7.), 0).Vector();
      const float Shade = FMath::FRandRange(.26f, .4f);
      FSoftPuffs::FPuff Puff;
      Puff.Location = Base + Out * 55. * Power + FVector::UpVector * 20.;
      Puff.Velocity = Out * FMath::FRandRange(48.f, 70.f) + FVector::UpVector * FMath::FRandRange(6.f, 16.f);
      Puff.Life = FMath::FRandRange(1.6f, 2.4f);
      Puff.StartSize = 45.f * Power;
      Puff.EndSize = 105.f * Power;
      Puff.Opacity = .95f;
      Smoke.Emit(Puff, FLinearColor(Shade, Shade * .95f, Shade * .9f));
    }
  }
  Smoke.Update(DeltaSeconds, Eye);
}
