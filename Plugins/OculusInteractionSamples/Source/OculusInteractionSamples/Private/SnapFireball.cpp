#include "SnapFireball.h"
#include "AlchemyWall.h"
#include "IsdkSamplePawnClass.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float FlightDuration = 0.68f;
constexpr float FlightSpeed = 1350.0f;

void AddFireSprite(AActor& Owner, UMaterialInterface* Fire, FVector Offset,
                   float Radius, float Duration, bool bSparks)
{
  if (!Fire)
  {
    return;
  }

  auto* Sprite = NewObject<UMaterialBillboardComponent>(&Owner);
  Sprite->SetupAttachment(Owner.GetRootComponent());
  Sprite->SetRelativeLocation(Offset);
  Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  auto* Material = UMaterialInstanceDynamic::Create(Fire, Sprite);
  Material->SetScalarParameterValue(TEXT("StartTime"), Owner.GetWorld()->GetTimeSeconds());
  Material->SetScalarParameterValue(TEXT("Lifetime"), Duration);
  Material->SetScalarParameterValue(TEXT("Burst"), bSparks ? 1.0f : 0.0f);
  Sprite->AddElement(Material, nullptr, false, Radius, Radius, nullptr);
  Sprite->RegisterComponent();
}

AActor* SpawnFlash(UWorld& World, FVector Position, float Lifetime)
{
  FActorSpawnParameters Params;
  Params.ObjectFlags |= RF_Transient;
  AActor* Flash = World.SpawnActor<AActor>(Params);
  if (Flash)
  {
    auto* Root = NewObject<USceneComponent>(Flash);
    Flash->SetRootComponent(Root);
    Root->SetWorldLocation(Position);
    Root->RegisterComponent();
    Flash->SetLifeSpan(Lifetime);
  }
  return Flash;
}
}

ASnapFireball::ASnapFireball()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FireOrigin")));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlameAsset(
      TEXT("/Game/Gloves/M_SnapFire.M_SnapFire"));
  static ConstructorHelpers::FObjectFinder<USoundBase> SoundAsset(
      TEXT("/Game/Gloves/S_FlameImpact.S_FlameImpact"));
  Fire = FlameAsset.Object;
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> BlueAsset(TEXT("/Game/Gloves/M_SnapFireBlue.M_SnapFireBlue"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> ArcAsset(TEXT("/Game/Gloves/M_SnapArc.M_SnapArc"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
  BlueFire = BlueAsset.Object;
  Arc = ArcAsset.Object;
  Plane = PlaneAsset.Object;
  ImpactSound = SoundAsset.Object;
  static ConstructorHelpers::FObjectFinder<USoundBase> BoomAsset(TEXT("/Game/Gloves/S_PlatformBoom.S_PlatformBoom"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> PillarAsset(TEXT("/Game/Gloves/M_PlatformPillar.M_PlatformPillar"));
  PlatformBoom = BoomAsset.Object;
  Pillar = PillarAsset.Object;
}

void ASnapFireball::Charge(AActor& Source)
{
  if (AActor* Flash = SpawnFlash(*Source.GetWorld(), Source.GetActorLocation(), 1.f))
  {
    AddFireSprite(*Flash, GetDefault<ASnapFireball>()->Fire, Source.GetActorForwardVector() * 32.,
                  56.f, 1.f, false);
  }
}

void ASnapFireball::BeginPlay()
{
  Super::BeginPlay();
  if (bSnapArc && Arc && Plane)
  {
    constexpr float BlueChance = 0.25f;
    const bool bBlue = BlueFire && FMath::FRand() < BlueChance;
    if (bBlue)
    {
      Fire = BlueFire;
    }
    ArcData = FLinearColor(0.f, bBlue ? 1.f : 0.f, FMath::FRand() * 2.f * PI);
    ArcInstance = UMaterialInstanceDynamic::Create(Arc, this);
    // Cross the strips so the trail stays visible from either eye.
    for (float Roll : {30.f, 120.f})
    {
      auto* Strip = NewObject<UStaticMeshComponent>(this);
      Strip->SetupAttachment(GetRootComponent());
      Strip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Strip->SetGenerateOverlapEvents(false);
      Strip->SetCastShadow(false);
      Strip->SetStaticMesh(Plane);
      Strip->SetMaterial(0, ArcInstance);
      Strip->SetRelativeRotation(FRotator(0.f, 0.f, Roll));
      Strip->SetVisibility(false);
      Strip->RegisterComponent();
      Ribbons.Add(Strip);
    }
  }
  if (AActor* Flash = SpawnFlash(*GetWorld(), GetActorLocation(), 0.24f))
  {
    AddFireSprite(*Flash, Fire, FVector::ZeroVector, 13.0f * Power, 0.24f, true);
  }
  AddFireSprite(*this, Fire, FVector::ZeroVector, (ArcInstance ? 7.f : 32.f) * Power, GetFlightDuration(), false);
}

void ASnapFireball::UpdateArc()
{
  // The engine plane spans 100 cm. Keep its leading edge on the swept tip.
  const float Length = FMath::Min(285.f, FlightTime * GetFlightSpeed());
  ArcData.R = FlightTime;
  ArcInstance->SetVectorParameterValue(TEXT("ArcData"), ArcData);
  for (auto& Strip : Ribbons)
  {
    Strip->SetRelativeLocation(FVector(-Length * .5f, 0, 0));
    Strip->SetRelativeScale3D(FVector(Length * .01f, FMath::Min(.85f, Length * .006f), 1));
    Strip->SetVisibility(Length > 0.f);
  }
}

float ASnapFireball::GetFlightDuration() const
{
  return bHostile ? 3.f : FlightDuration * (1.0f + 0.4f * (Power - 1.0f));
}

float ASnapFireball::GetFlightSpeed() const
{
  return bHostile ? 425.f : FlightSpeed / FMath::Sqrt(Power);
}

void ASnapFireball::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  const float Duration = GetFlightDuration();
  const float Step = FMath::Min(DeltaSeconds, Duration - FlightTime);
  const FVector Start = GetActorLocation();
  const FVector End = Start + GetActorForwardVector() * GetFlightSpeed() * Step;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(SnapFireball), false, this);
  Query.AddIgnoredActor(GetOwner());
  FHitResult Hit;
  // Sweep the full frame distance so fast shots also hit thin surfaces.
  if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility,
                                       FCollisionShape::MakeSphere(6.0f * Power), Query))
  {
    auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
    const bool bPlatformHit = !bHostile && Wall && Wall->IsPlatform();
    if (bPlatformHit)
    {
      DetonatePlatform(Wall->GetActorLocation());
    }
    else
    {
      Explode(Hit);
    }
    if (bHostile)
    {
      if (auto* Player = Cast<AIsdkSamplePawnClass>(Hit.GetActor()))
      {
        UGameplayStatics::ApplyDamage(Player, 20.f, nullptr, this, nullptr);
      }
    }
    if (!bHostile && Wall && (bSnapArc || bPlatformHit))
    {
      Wall->Shatter(Hit);
    }
    Destroy();
    return;
  }

  SetActorLocation(End);
  FlightTime += Step;
  if (ArcInstance)
  {
    UpdateArc();
  }
  if (FlightTime >= Duration)
  {
    Destroy();
  }
}

void ASnapFireball::DetonatePlatform(FVector Center)
{
  UGameplayStatics::PlaySoundAtLocation(this, PlatformBoom ? PlatformBoom.Get() : ImpactSound.Get(), Center);
  AActor* Flash = SpawnFlash(*GetWorld(), Center, 1.15f);
  if (!Flash)
  {
    return;
  }
  AddFireSprite(*Flash, Fire, FVector(0,0,65), 335.f, .68f, true);
  AddFireSprite(*Flash, Fire, FVector(0,0,120), 210.f, .92f, false);
  for (int32 Index = 0; Index < 5; ++Index)
  {
    const FVector Offset = FRotator(0, Index * 72., 0).Vector() * 105. + FVector(0,0,42);
    AddFireSprite(*Flash, Fire, Offset, 96.f, .72f + Index * .09f, false);
  }
  if (Plane && Pillar)
  {
    auto* Glow = UMaterialInstanceDynamic::Create(Pillar, Flash);
    Glow->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds());
    Glow->SetScalarParameterValue(TEXT("Ice"), ArcData.G);
    for (float Yaw : {0.f, 90.f})
    {
      auto* Sheet = NewObject<UStaticMeshComponent>(Flash);
      Sheet->SetupAttachment(Flash->GetRootComponent());
      Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Sheet->SetCastShadow(false);
      Sheet->SetStaticMesh(Plane);
      Sheet->SetMaterial(0, Glow);
      Sheet->SetRelativeTransform(FTransform(FRotator(90,Yaw,0), FVector(0,0,410), FVector(8.2,4.6,1)));
      Sheet->RegisterComponent();
    }
  }
}

void ASnapFireball::Explode(const FHitResult& Hit)
{
  const FVector Center = Hit.ImpactPoint + Hit.ImpactNormal * 8.0f * Power;
  if (AActor* Flash = SpawnFlash(*GetWorld(), Center, 0.72f))
  {
    AddFireSprite(*Flash, Fire, FVector::ZeroVector, 160.0f * Power, 0.39f, true);
    AddFireSprite(*Flash, Fire, FVector::ZeroVector, 108.0f * Power, 0.48f, false);
    const FVector Side = FVector::CrossProduct(FVector::UpVector, GetActorForwardVector()).GetSafeNormal();
    AddFireSprite(*Flash, Fire, (FVector::UpVector * 35.0f + Side * 24.0f) * Power, 64.0f * Power, 0.59f, false);
    AddFireSprite(*Flash, Fire, (FVector::UpVector * 51.0f - Side * 18.0f) * Power, 56.0f * Power, 0.72f, false);
  }
  if (ImpactSound)
  {
    UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Hit.ImpactPoint);
  }
}
