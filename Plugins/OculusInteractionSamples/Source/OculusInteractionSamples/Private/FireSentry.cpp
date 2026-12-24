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
  if (Mode == ELaunch::Punch)
  {
    // Transfer momentum to the entire body, then drive the chest ahead of the hips.
    const double Force = FMath::Clamp((Direction.Size()-1250.)/950.,0.,1.);
    const double UpSpeed = FMath::Clamp(380.+Force*210.+Direction.Z*.24,180.,840.);
    Ragdoll->SetAllPhysicsLinearVelocity(Away*(870.+Force*620.) + FVector::UpVector*UpSpeed);
    Ragdoll->AddImpulse(Away*(325.+Force*255.)+FVector::UpVector*85.,TEXT("spine_03"),true);
    Ragdoll->WakeAllRigidBodies();
    return;
  }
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

void AFireSentry::Rush()
{
  if (bDefeated || IsAirborne()) return;
  RushTime = 4.5f;
  UntilShot = 2.f;
  bCharging = false;
  Meter->SetTextRenderColor(FColor(255,110,45));
  Meter->SetText(FText::FromString(TEXT("RUSH")));
}

bool AFireSentry::AdvanceRush(FVector Aim, float Dt)
{
  RushTime = FMath::Max(0.f,RushTime-Dt);
  BraceTime = FMath::Max(0.f,BraceTime-Dt);
  const FVector Here = GetActorLocation();
  FCollisionQueryParams Query(SCENE_QUERY_STAT(Rush),false,this);
  Query.AddIgnoredActor(GetOwner());
  if (BraceTime > 0.f) return true;
  if (Aim.Size2D() <= 115.)
  {
    if (!GetWorld()->LineTraceTestByChannel(Here,Here+Aim,ECC_Visibility,Query))
      UGameplayStatics::ApplyDamage(GetOwner(),20.f,nullptr,this,nullptr);
    RushTime = 0.f;
  }
  if (!IsRushing())
  {
    Meter->SetText(FText::GetEmpty());
    return false;
  }
  const FVector Next = Here + Aim.GetSafeNormal2D()*FMath::Min(175.*Dt,Aim.Size2D()-110.);
  FHitResult Floor;
  if (GetWorld()->LineTraceSingleByChannel(Floor,Next-FVector(0,0,112),Next-FVector(0,0,155),ECC_Visibility,Query)
      && Floor.ImpactNormal.Z > .8 && !Cast<AFireSentry>(Floor.GetActor()))
  {
    const FVector End = Floor.ImpactPoint+FVector(0,0,135);
    const FVector Offset(0,0,40);
    if (!GetWorld()->SweepTestByChannel(Here-Offset,End-Offset,FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeCapsule(28.f,90.f),Query))
      SetActorLocation(End);
  }
  return true;
}

bool AFireSentry::PopUp()
{
  if (!IsRushing() || bDefeated) return false;
  const FVector Start = GetActorLocation()-FVector(0,0,42);
  FHitResult Roof;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(PillarLift),false,this);
  Query.AddIgnoredActor(GetOwner());
  Lift = 155.;
  if (GetWorld()->SweepSingleByChannel(Roof,Start,Start+FVector(0,0,Lift),FQuat::Identity,
      ECC_Visibility,FCollisionShape::MakeCapsule(26.f,90.f),Query))
    Lift = Roof.Distance-2.;
  if (Lift < 35.) return false;
  GroundZ = GetActorLocation().Z;
  RushTime = BraceTime = 0.f;
  AirTime = HangTime;
  Meter->SetTextRenderColor(FColor(255,219,63));
  Meter->SetText(FText::FromString(TEXT("SNAP")));
  return true;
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
  if (IsAirborne())
  {
    AirTime = FMath::Max(0.f,AirTime-DeltaSeconds);
    const double T = 1.-AirTime/HangTime;
    FVector Position = GetActorLocation();
    Position.Z = GroundZ+Lift*4.*T*(1.-T);
    SetActorLocation(Position);
    if (!IsAirborne()) Meter->SetText(FText::GetEmpty());
  }
  Manny->UpdateSentry(MotionTime, IsAirborne() ? 1.f : FMath::SmoothStep(0.f,.48f,BurnTime),
      bCharging, IsRushing() && BraceTime<=0.f);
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
    if (IsRushing()) { RushTime = 0.f; Meter->SetText(FText::GetEmpty()); }
    UntilShot = 4.f + ShotOffset;
    bCharging = false;
    return;
  }
  const FVector Aim = Camera->GetComponentLocation() - FVector::UpVector * 35. - GetActorLocation();
  SetActorRotation(FRotator(0,Aim.Rotation().Yaw,0));
  if (IsAirborne() || (IsRushing() && AdvanceRush(Aim,DeltaSeconds))) return;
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
    UntilShot = ShotInterval;
    bCharging = false;
  }
}

