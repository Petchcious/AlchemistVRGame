#include "FireSentry.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "IsdkSamplePawnClass.h"
#include "SnapFireball.h"
#include "Camera/CameraComponent.h"
#include "VRMannequin.h"
#include "Components/CapsuleComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFireSentry::AFireSentry()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
  Firelight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Firelight"));
  Firelight->SetupAttachment(GetRootComponent());
  Firelight->SetMobility(EComponentMobility::Movable);
  Firelight->SetCastShadows(false);
  Firelight->SetIntensityUnits(ELightUnits::Lumens);
  Firelight->SetIntensity(0.f);
  Firelight->SetVisibility(false);
  static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(
      TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
  static ConstructorHelpers::FObjectFinder<UPhysicsAsset> Physics(
      TEXT("/Game/Characters/Mannequins/Rigs/PA_Mannequin.PA_Mannequin"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Sear(
      TEXT("/Game/Gloves/FireSFX/S_FireSizzleSearLoopClip.S_FireSizzleSearLoopClip"));
  SizzleSound = Sear.Object;
  Target = CreateDefaultSubobject<UCapsuleComponent>(TEXT("HitTarget"));
  Target->SetupAttachment(GetRootComponent());
  Target->InitCapsuleSize(28.f, 92.f);
  Target->SetRelativeLocation(FVector(0,0,-42));
  Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
  Target->SetCollisionResponseToAllChannels(ECR_Ignore);
  Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
  Manny = CreateDefaultSubobject<UVRMannequin>(TEXT("SentryManny"));
  Manny->SetupAttachment(GetRootComponent());
  Manny->SetRelativeTransform(FTransform(FRotator(0,-90,0), FVector(0,0,-135)));
  Manny->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Manny->SetSkinnedAssetAndUpdate(Model.Object);
  Ragdoll = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RagdollManny"));
  Ragdoll->SetupAttachment(GetRootComponent());
  Ragdoll->SetRelativeTransform(Manny->GetRelativeTransform());
  Ragdoll->SetVisibility(false);
  Ragdoll->SetCollisionProfileName(TEXT("Ragdoll"));
  Ragdoll->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Ragdoll->SetSkeletalMesh(Model.Object);
  Ragdoll->SetPhysicsAsset(Physics.Object);
  Ragdoll->SetComponentTickEnabled(false);
  Meter = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SnapCharge"));
  Meter->SetupAttachment(GetRootComponent());
  Meter->SetRelativeLocation(FVector(0,0,87));
  Meter->SetHorizontalAlignment(EHTA_Center);
  Meter->SetWorldSize(16.f);
  Meter->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Meter->SetText(FText::GetEmpty());
}

void AFireSentry::Sizzle(USceneComponent* Parent, FName Bone, float Seconds)
{
  if (IsValid(SizzleAudio)) SizzleAudio->FadeOut(.15f, 0.f);
  SizzleAudio = UGameplayStatics::SpawnSoundAttached(SizzleSound, Parent, Bone, FVector::ZeroVector,
      EAttachLocation::KeepRelativeOffset, true, 1.f, FMath::FRandRange(.94f, 1.06f));
  if (SizzleAudio) SizzleAudio->FadeOut(Seconds, 0.f);
}

void AFireSentry::Ignite(UMaterialInterface* Fire)
{
  if (bDefeated || !Fire) return;
  BurnTime = 1.65f;
  for (auto& Flame : Flames) Flame->DestroyComponent();
  Flames.Reset();
  for (FName Bone : {FName("spine_03"), FName("upperarm_l"), FName("upperarm_r"), FName("pelvis")})
  {
    auto* Sprite = NewObject<UMaterialBillboardComponent>(this);
    Sprite->SetupAttachment(Manny, Bone);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto* Mat = UMaterialInstanceDynamic::Create(Fire, Sprite);
    Mat->SetScalarParameterValue(TEXT("StartTime"), GetWorld()->GetTimeSeconds());
    Mat->SetScalarParameterValue(TEXT("Lifetime"), BurnTime);
    Mat->SetScalarParameterValue(TEXT("Burst"), 0.f);
    const float Size = Bone == TEXT("spine_03") ? 42.f : 26.f;
    Sprite->AddElement(Mat, nullptr, false, Size, Size, nullptr);
    Sprite->RegisterComponent();
    Flames.Add(Sprite);
  }
  Sizzle(Manny, TEXT("spine_03"), BurnTime + .3f);
}

void AFireSentry::LaunchRagdoll(FVector Direction, ELaunch Mode)
{
  if (!bDefeated || Ragdoll->IsVisible()) return;
  for (auto& Flame : Flames) Flame->DestroyComponent();
  Flames.Reset();
  Manny->SetVisibility(false);
  Ragdoll->SetVisibility(true);
  Ragdoll->SetComponentTickEnabled(true);
  Ragdoll->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
  Ragdoll->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
  Ragdoll->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
  Ragdoll->SetSimulatePhysics(true);
  Ragdoll->SetAllBodiesSimulatePhysics(true);
  // Start Chaos at the last flinch pose, not the reference pose.
  for (int32 I = 0; I < Manny->GetNumBones(); ++I)
  {
    const FName Bone = Manny->GetBoneName(I);
    if (auto* Body = Ragdoll->GetBodyInstance(Bone))
    {
      Body->SetBodyTransform(Manny->GetBoneTransform(I), ETeleportType::TeleportPhysics);
    }
  }
  const FVector Away = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, -GetActorForwardVector());
  const bool bLift = Mode == ELaunch::Floor;
  Ragdoll->SetAllPhysicsLinearVelocity(bLift ? Away * 140. + FVector::UpVector * 1040.
                                           : Away * 650. + FVector::UpVector * 440.);
  Ragdoll->AddImpulse(bLift ? FVector::UpVector * 180. : Away * 290. + FVector::UpVector * 150., TEXT("pelvis"), true);
  Ragdoll->WakeAllRigidBodies();
  // The body keeps searing as the smoke clears.
  if (Mode == ELaunch::Fire) Sizzle(Ragdoll, TEXT("pelvis"), 3.6f);
}

void AFireSentry::KnockAway(FVector Direction, ELaunch Mode)
{
  if (bDefeated) return;
  RegisterSnap(true);
  LaunchRagdoll(Direction, Mode);
}

bool AFireSentry::RegisterSnap(bool bPaired)
{
  if (Stacks == MaxStacks || bPaired)
  {
    bDefeated = true;
    Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Meter->SetVisibility(false);
    SetLifeSpan(4.f);
    return true;
  }
  ++Stacks;
  Meter->SetTextRenderColor(Stacks == MaxStacks ? FColor(255,219,63) : FColor::White);
  Meter->SetText(FText::FromString(Stacks == MaxStacks ? FString(TEXT("READY"))
      : FString::Printf(TEXT("%d / %d"), Stacks, MaxStacks)));
  return false;
}

void AFireSentry::PulseFirelight(FVector Contact, bool bIce, bool bFinal)
{
  LightTime = bFinal ? .62f : .38f;
  LightPeak = bFinal ? 42000.f : 8000.f + Stacks * 3000.f;
  Firelight->SetWorldLocation(Contact);
  Firelight->SetCastShadows(bFinal);
  Firelight->SetLightColor(bIce ? FLinearColor(.12f,.52f,1.f) : FLinearColor(1.f,.31f,.035f));
  Firelight->SetAttenuationRadius(bFinal ? 650.f : 340.f);
  Firelight->SetIntensity(LightPeak);
  Firelight->SetVisibility(true);
}

void AFireSentry::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  if (LightTime > 0.f)
  {
    LightTime = FMath::Max(0.f, LightTime - DeltaSeconds);
    Firelight->SetIntensity(LightPeak * FMath::SmoothStep(0.f, bDefeated ? .62f : .38f, LightTime));
    Firelight->SetVisibility(LightTime > 0.f);
  }
  if (bDefeated) return;
  MotionTime += DeltaSeconds;
  BurnTime = FMath::Max(0.f, BurnTime - DeltaSeconds);
  Manny->UpdateSentry(MotionTime, FMath::SmoothStep(0.f,.48f,BurnTime), bCharging);
  if (BurnTime <= 0.f && !Flames.IsEmpty())
  {
    for (auto& Flame : Flames) Flame->DestroyComponent();
    Flames.Reset();
  }
  auto* Player = Cast<AIsdkSamplePawnClass>(GetOwner());
  if (!IsValid(Player))
  {
    Destroy();
    return;
  }
  auto* Camera = Player->FindComponentByClass<UCameraComponent>();
  if (!Camera || Player->Health <= 0 || !Player->IsLocallyControlled())
  {
    UntilShot = 4.f + ShotOffset;
    bCharging = false;
    return;
  }
  const FVector Aim = Camera->GetComponentLocation() - FVector::UpVector * 35. - GetActorLocation();
  SetActorRotation(FRotator(0,Aim.Rotation().Yaw,0));
  UntilShot -= DeltaSeconds;
  if (!bCharging && UntilShot <= 1.f)
  {
    ASnapFireball::Charge(*this);
    bCharging = true;
  }
  if (UntilShot <= 0.f)
  {
    // Start inside our own ignored mesh so even cover flush against it blocks the shot.
    const FTransform Shot(Aim.Rotation(), GetActorLocation());
    if (auto* Ball = GetWorld()->SpawnActorDeferred<ASnapFireball>(ASnapFireball::StaticClass(),
        Shot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
      Ball->SetHostile();
      Ball->FinishSpawning(Shot);
    }
    UntilShot = 6.f;
    bCharging = false;
  }
}

