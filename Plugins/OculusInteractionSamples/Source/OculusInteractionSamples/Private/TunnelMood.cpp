#include "TunnelMood.h"

#include "AlchemyWall.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float LampReach = 1700.f;
constexpr float LampSettle = .28f;  // Per second. Must outlast the blast's own light, about 1.5 s.
constexpr float QuietVolume = .5f;
constexpr float DuckedVolume = .12f;
}

ATunnelMood::ATunnelMood()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Mood")));
  static ConstructorHelpers::FObjectFinder<USoundBase> Wind(TEXT("/Game/FMATunnel/S_TunnelAmbienceLoop.S_TunnelAmbienceLoop"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Inferno(
      TEXT("/Game/Gloves/FireSFX/S_FireRoarInfernoLoopClip.S_FireRoarInfernoLoopClip"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Puff(TEXT("/Game/Gloves/M_SoftPuff.M_SoftPuff"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  Roar = Inferno.Object;
  Plane = PlaneAsset.Object;
  Chip = Cube.Object;
  DustMaterial = Puff.Object;
  ChipMaterial = Stone.Object;
  Ambience = CreateDefaultSubobject<UAudioComponent>(TEXT("Ambience"));
  Ambience->SetupAttachment(GetRootComponent());
  Ambience->SetSound(Wind.Object);
  Ambience->bAllowSpatialization = false;
  Ambience->SetVolumeMultiplier(QuietVolume);
}

void ATunnelMood::BeginPlay()
{
  Super::BeginPlay();
  for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
  {
    if (It->ActorHasTag(TEXT("FMATunnel")))
    {
      FLamp Lamp;
      Lamp.Light = It->PointLightComponent;
      Lamp.Home = It->GetActorLocation();
      Lamp.Intensity = It->PointLightComponent->Intensity;
      Lamp.Phase = Lamp.Home.X * .0024f;  // Flame, halo and light of one lantern dim together.
      Lamps.Add(Lamp);
    }
  }
  for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
  {
    UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
    const UMaterialInterface* Look = Mesh->GetMaterial(0);
    if (!Look || (Look->GetFName() != TEXT("M_FT_Lantern") && Look->GetFName() != TEXT("M_FT_Halo")))
    {
      continue;
    }
    FLamp Lamp;
    Lamp.Home = Mesh->Bounds.Origin;
    Lamp.Phase = Lamp.Home.X * .0024f;
    Lamp.Glow = Mesh->CreateDynamicMaterialInstance(0);
    Glows.Add(Lamp.Glow.Get());
    Lamps.Add(Lamp);
  }
  Dust.Init(*this, Plane, DustMaterial, 24);
}

void ATunnelMood::Shake(UWorld& World, const FVector& Center, float Strength)
{
  for (TActorIterator<ATunnelMood> It(&World); It; ++It)
  {
    It->React(Center, Strength);
    return;
  }
}

void ATunnelMood::React(const FVector& Center, float Strength)
{
  for (FLamp& Lamp : Lamps)
  {
    const float Near = 1.f - FVector::Distance(Lamp.Home, Center) / LampReach;
    Lamp.Shake = FMath::Max(Lamp.Shake, FMath::Clamp(Near * 1.6f, 0.f, 1.f) * Strength);
  }
  // Explosions in a chain count as one event for the falling stones and the roar.
  const bool bFresh = Calm < 2.3f;
  Epicenter = Center;
  Shedding = 1.1f;
  Calm = 2.6f;
  if (!bFresh)
  {
    return;
  }
  DropChips();
  Ambience->AdjustVolume(.15f, DuckedVolume);
  if (auto* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Roar, Center, FRotator::ZeroRotator, .5f * Strength, .72f))
  {
    Audio->FadeOut(2.2f, 0.f);
  }
}

bool ATunnelMood::FindVault(FVector& Point) const
{
  const FVector Up(FMath::FRandRange(-.9, .9), FMath::FRandRange(-.5, .5), 1.);
  FHitResult Hit;
  if (!GetWorld()->LineTraceSingleByObjectType(Hit, Epicenter + FVector::UpVector * 20., Epicenter + Up * 900.,
      FCollisionObjectQueryParams(ECC_WorldStatic)) || Hit.ImpactNormal.Z > -.2)
  {
    return false;
  }
  Point = Hit.ImpactPoint + Hit.ImpactNormal * 12.;
  return true;
}

void ATunnelMood::DropChips()
{
  AActor* Debris = AAlchemyWall::CreateDebris(*GetWorld(), Epicenter);
  for (int32 Index = 0; Debris && Index < 10; ++Index)
  {
    FVector Point;
    if (!FindVault(Point))
    {
      continue;
    }
    auto* Rock = NewObject<UStaticMeshComponent>(Debris);
    Rock->SetStaticMesh(Chip);
    Rock->SetMaterial(0, ChipMaterial);
    Rock->SetWorldTransform(FTransform(FMath::VRand().Rotation(), Point, FVector(1., .7, .6) * FMath::FRandRange(.02, .06)));
    Rock->SetCastShadow(false);
    Rock->SetGenerateOverlapEvents(false);
    Rock->SetCollisionObjectType(ECC_PhysicsBody);
    Rock->SetCollisionResponseToAllChannels(ECR_Ignore);
    Rock->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Rock->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    Rock->RegisterComponent();
    Rock->SetSimulatePhysics(true);
  }
}

void ATunnelMood::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  const float Now = GetWorld()->GetTimeSeconds();
  for (FLamp& Lamp : Lamps)
  {
    if (Lamp.Shake <= 0.f)
    {
      continue;
    }
    Lamp.Shake = FMath::Max(0.f, Lamp.Shake - DeltaSeconds * LampSettle);
    // Deep, uneven dips. Stays below three per second: faster flashing is unsafe in a headset.
    const float Wave = FMath::SmoothStep(-.35f, .45f,
        FMath::Sin(Now * 11.f + Lamp.Phase + 1.3f * FMath::Sin(Now * 3.1f + Lamp.Phase)));
    const float Level = 1.f - .92f * FMath::Min(1.f, Lamp.Shake * 1.6f) * Wave;
    if (UPointLightComponent* Light = Lamp.Light.Get())
    {
      Light->SetIntensity(Lamp.Intensity * Level);
      Light->SetWorldLocation(Lamp.Home + FVector(FMath::Sin(Now * 9.f + Lamp.Phase), FMath::Cos(Now * 7.f + Lamp.Phase),
          0.) * 14. * Lamp.Shake);
    }
    if (UMaterialInstanceDynamic* Glow = Lamp.Glow.Get())
    {
      Glow->SetScalarParameterValue(TEXT("Flicker"), Level);
    }
  }
  if (Shedding > 0.f)
  {
    Shedding -= DeltaSeconds;
    NextDust -= DeltaSeconds;
    FVector Point;
    if (NextDust <= 0.f && FindVault(Point))
    {
      NextDust = .05f;
      FSoftPuffs::FPuff Puff;
      Puff.Location = Point;
      Puff.Velocity = FVector(FMath::FRandRange(-12., 12.), FMath::FRandRange(-12., 12.), FMath::FRandRange(-190., -90.));
      Puff.Life = FMath::FRandRange(1.8f, 2.8f);
      Puff.StartSize = 35.f;
      Puff.EndSize = FMath::FRandRange(110.f, 180.f);
      Puff.Opacity = .38f;
      Dust.Emit(Puff, FLinearColor(.15f, .115f, .08f));
    }
  }
  if (Calm > 0.f && (Calm -= DeltaSeconds) <= 0.f)
  {
    Ambience->AdjustVolume(3.f, QuietVolume);
  }
  const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
  Dust.Update(DeltaSeconds, Camera ? Camera->GetCameraLocation() : FVector::ZeroVector);
}

int32 ATunnelMood::CountShakingLamps() const
{
  int32 Count = 0;
  for (const FLamp& Lamp : Lamps)
  {
    Count += Lamp.Shake > 0.f;
  }
  return Count;
}
