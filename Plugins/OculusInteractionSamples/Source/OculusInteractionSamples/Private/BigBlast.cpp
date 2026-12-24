#include "BigBlast.h"

#include "SnapFireball.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "IXRTrackingSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<float> CVarBlastFlash(TEXT("Alchemy.BlastFlash"), 1.f,
    TEXT("Strength of the dark frame and white-out on a big explosion, 0 to 1."));
static TAutoConsoleVariable<float> CVarBlastShake(TEXT("Alchemy.BlastShake"), 1.f,
    TEXT("Strength of the view shake on a big explosion, 0 to 1."));

void UBlastShake::Start(float InStrength)
{
  Strength = FMath::Clamp(InStrength, 0.f, 1.f);
  Age = 0.f;
}

bool UBlastShake::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
  if (Age >= Seconds)
  {
    return false;
  }
  Age += DeltaTime;
  const float Fade = Strength * FMath::Square(FMath::Max(0.f, 1.f - Age / Seconds));
  // Two unrelated waves per axis. Starts at zero, so the first frame does not jump.
  const auto Wave = [this](float A, float B)
  {
    return .65f * FMath::Sin(Age * A) + .35f * FMath::Sin(Age * B);
  };
  const FVector Shift(.4f * Wave(61.f, 97.f), Wave(73.f, 109.f), .8f * Wave(83.f, 127.f));
  InOutPOV.Location += InOutPOV.Rotation.RotateVector(Shift) * MaxShift * .75 * Fade;
  if (!(GEngine && GEngine->XRSystem.IsValid() && GEngine->XRSystem->IsHeadTrackingAllowed()))
  {
    InOutPOV.Rotation.Roll += 1.6f * Fade * Wave(67.f, 103.f);
  }
  return false;
}

ABigBlast::ABigBlast()
{
  PrimaryActorTick.bCanEverTick = true;
  // After the head has moved, so the veil stays centred on the eyes.
  PrimaryActorTick.TickGroup = TG_PostUpdateWork;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Center")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> BlastAsset(TEXT("/Game/Gloves/M_BigBlast.M_BigBlast"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> VeilAsset(TEXT("/Game/Gloves/M_BlastVeil.M_BlastVeil"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> CurlAsset(TEXT("/Game/Gloves/M_CurlSmoke.M_CurlSmoke"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Heavy(TEXT("/Game/Gloves/FireSFX/S_FireExplosionHeavy01.S_FireExplosionHeavy01"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Roar(TEXT("/Game/Gloves/FireSFX/S_FireRoarInfernoLoopClip.S_FireRoarInfernoLoopClip"));
  SmokeMaterial = CurlAsset.Object;
  PillarSound = Heavy.Object;
  RoarSound = Roar.Object;
  const auto Add = [this](const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material, int32 Order)
  {
    auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Part->SetupAttachment(GetRootComponent());
    Part->SetStaticMesh(Mesh);
    Part->SetMaterial(0, Material);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCastShadow(false);
    Part->SetTranslucentSortPriority(Order);
    return Part;
  };
  Blast = Add(TEXT("Blast"), Plane.Object, BlastAsset.Object, 6);
  Blast->SetRelativeScale3D(FVector(18.));
  Veil = Add(TEXT("Veil"), Ball.Object, VeilAsset.Object, 100);
  Veil->SetRelativeScale3D(FVector(.9));
  Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
  Light->SetupAttachment(GetRootComponent());
  Light->SetMobility(EComponentMobility::Movable);
  Light->SetCastShadows(false);
  Light->SetIntensityUnits(ELightUnits::Lumens);
  Light->SetIntensity(0.f);
  Light->SetAttenuationRadius(2000.f);
}

ABigBlast* ABigBlast::Raise(UWorld& World, const FVector& Center, bool bIce, float BoomDelay)
{
  for (TActorIterator<ABigBlast> It(&World); It; ++It)
  {
    const float SincePillar = It->Age - It->Boom - PillarAt;
    if (It->Age < MinGap || (!It->bCalm && SincePillar > -.1f && SincePillar < MinGap))
    {
      return nullptr;
    }
  }
  for (TActorIterator<ABigBlast> It(&World); It; ++It)
  {
    It->Calm();
    // Two of these sheets over each other are too much for the eye and the GPU. The smoke stays.
    It->bReplaced |= FVector::Dist2D(It->GetActorLocation(), Center) < 400.;
  }
  auto* Big = World.SpawnActor<ABigBlast>(Center, FRotator::ZeroRotator);
  if (Big)
  {
    Big->Start(bIce, BoomDelay);
  }
  return Big;
}

void ABigBlast::Calm()
{
  bCalm = true;
  for (UStaticMeshComponent* Part : {Blast.Get(), Veil.Get()})
  {
    if (auto* Look = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)))
    {
      Look->SetScalarParameterValue(TEXT("Calm"), 1.f);
    }
  }
}

void ABigBlast::Start(bool bInIce, float BoomDelay)
{
  bIce = bInIce;
  Boom = BoomDelay;
  SetLifeSpan(Boom + PillarAt + 4.4f);
  const float Seed = FMath::FRand();
  for (UStaticMeshComponent* Part : {Blast.Get(), Veil.Get()})
  {
    if (auto* Look = Part->CreateDynamicMaterialInstance(0))
    {
      Look->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds());
      Look->SetScalarParameterValue(TEXT("Boom"), Boom);
      Look->SetScalarParameterValue(TEXT("Ice"), bIce ? 1.f : 0.f);
      Look->SetScalarParameterValue(TEXT("Seed"), Seed);
      Look->SetScalarParameterValue(TEXT("Pillar"), PillarAt);
      VeilLook = Look;
    }
  }
  FHitResult Ground;
  const FVector Center = GetActorLocation();
  FloorZ = Center.Z - 135.;
  if (GetWorld()->LineTraceSingleByObjectType(Ground, Center, Center - FVector::UpVector * 900.,
      FCollisionObjectQueryParams(ECC_WorldStatic)))
  {
    FloorZ = Ground.ImpactPoint.Z;
    if (auto* Look = Cast<UMaterialInstanceDynamic>(Blast->GetMaterial(0)))
    {
      Look->SetScalarParameterValue(TEXT("Floor"), Ground.Distance * .01f);
    }
  }
  Tick(0.f);
}

void ABigBlast::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  Age += DeltaSeconds;
  const float Since = Age - Boom;
  auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
  const FVector Center = GetActorLocation();
  const FVector Eye = Camera ? Camera->GetCameraLocation() : Center + FVector(600, 0, 0);
  const FVector ToEye = Eye - Center;
  const FVector Facing = ToEye.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
  // Full strength up to five metres, nothing beyond twenty-five.
  const float Near = 1.f - FMath::SmoothStep(500.f, 2500.f, float(ToEye.Size()));
  // Behind the victim until the blast, so they stand as a silhouette. Then in front of them.
  const double Ahead = Since < 0.f ? -60. : FMath::Min(150., ToEye.Size() * .4);
  Blast->SetWorldLocationAndRotation(Center + Facing * Ahead, FRotationMatrix::MakeFromZX(Facing, FVector::UpVector).ToQuat());
  // The last second shows embers only.
  Blast->SetVisibility(!bReplaced && Since < FireSeconds + 1.6f);

  const float Flash = FMath::Clamp(CVarBlastFlash.GetValueOnGameThread(), 0.f, 1.f) * Near;
  // Clear until the dark frame, but shown from the start: a mesh first shown on that frame can come too late.
  Veil->SetVisibility(Camera && Flash > 0.f && (Since < .75f || (!bCalm && Since > PillarAt - .3f && Since < PillarAt + .65f)));
  Veil->SetWorldLocation(Eye);
  if (VeilLook)
  {
    VeilLook->SetScalarParameterValue(TEXT("Strength"), Flash);
    VeilLook->SetVectorParameterValue(TEXT("Aim"), FLinearColor(FVector(-Facing)));
  }
  // White flash, then steady fire that wavers slowly, dark for a moment, and the pillar.
  const float Up = Since - PillarAt;
  float Level = FMath::SmoothStep(-.01f, .03f, Since) * (1.f - FMath::SmoothStep(.12f, .7f, Since));
  Level = FMath::Max(Level, FMath::SmoothStep(0.f, .1f, Since) * (.17f + .025f * FMath::Sin(Since * 11.f)) *
      (1.f - FMath::SmoothStep(PillarAt - .4f, PillarAt - .1f, Since)));
  Level = FMath::Max(Level, (bCalm ? .18f : .42f) * FMath::SmoothStep(0.f, .05f, Up) * (1.f - FMath::SmoothStep(.35f, .95f, Up)));
  if (bReplaced) Level = 0.f;
  // Gold while it flashes, deep orange while it burns.
  const float Burn = FMath::SmoothStep(.1f, .45f, Since);
  Light->SetLightColor(bIce ? FMath::Lerp(FLinearColor(.35f, .7f, 1.f), FLinearColor(.08f, .36f, 1.f), Burn)
                            : FMath::Lerp(FLinearColor(1.f, .52f, .16f), FLinearColor(1.f, .24f, .03f), Burn));
  Light->SetIntensity(110000.f * Level);
  Light->SetVisibility(Level > 0.f);

  if (!bBoomed && Since >= 0.f)
  {
    bBoomed = true;
    Shake(Camera, Near);
    ABlastCloud::MarkFloor(*GetWorld(), Center, 970.f, bIce);
    if (auto* Roar = UGameplayStatics::SpawnSoundAttached(RoarSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
        EAttachLocation::KeepRelativeOffset, true, .7f))
    {
      Roar->FadeOut(FireSeconds, 0.f);
    }
  }
  if (!bSmoked && Up >= -.1f)
  {
    bSmoked = true;
    RaiseSmoke(Eye);
  }
  if (!bPillar && Up >= 0.f)
  {
    bPillar = true;
    if (!bReplaced)
    {
      UGameplayStatics::PlaySoundAtLocation(this, PillarSound, Center, .85f, FMath::FRandRange(.86f, .94f));
      if (!bCalm) Shake(Camera, Near * .55f);
    }
  }
  for (UStaticMeshComponent* Bank : Smoke)
  {
    const FVector Away = (Eye - Bank->GetComponentLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
    Bank->SetWorldRotation(FRotationMatrix::MakeFromXZ(FVector::UpVector, Away).ToQuat());
  }
}

void ABigBlast::Shake(APlayerCameraManager* Camera, float Strength)
{
  Strength *= FMath::Clamp(CVarBlastShake.GetValueOnGameThread(), 0.f, 1.f);
  if (!Camera || Strength <= 0.f)
  {
    return;
  }
  auto* Mover = Cast<UBlastShake>(Camera->FindCameraModifierByClass(UBlastShake::StaticClass()));
  if (!Mover)
  {
    Mover = Cast<UBlastShake>(Camera->AddNewCameraModifier(UBlastShake::StaticClass()));
  }
  if (Mover)
  {
    Mover->Start(Strength);
  }
}

void ABigBlast::RaiseSmoke(const FVector& Eye)
{
  const FVector Base(GetActorLocation().X, GetActorLocation().Y, FloorZ);
  const FVector Facing = (Eye - Base).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
  const FVector Across = FVector::CrossProduct(Facing, FVector::UpVector);  // The way UV.y runs.
  const double Room = FVector::Dist2D(Eye, Base) * .5;
  for (int32 Index = 0; Index < SmokeBanks; ++Index)
  {
    // Left and right in turn, from back to front, with a gap in the middle where the pillar stood.
    const double Aside = (Index % 2 ? 1. : -1.) * FMath::FRandRange(150., 320.);
    // Leave air in front of a player who stands close.
    const double Toward = FMath::Min(-190. + 380. * Index / (SmokeBanks - 1) + FMath::FRandRange(-40., 40.), Room);
    const FVector Out = Across * Aside + Facing * Toward;
    const double High = FMath::FRandRange(270., 440.);
    auto* Bank = NewObject<UStaticMeshComponent>(this);
    Bank->SetupAttachment(GetRootComponent());
    Bank->SetStaticMesh(Blast->GetStaticMesh());
    Bank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bank->SetCastShadow(false);
    Bank->SetTranslucentSortPriority(Toward > 0. ? 7 : 5);
    Bank->SetWorldLocation(Base + Out + FVector::UpVector * High * .5);
    Bank->SetWorldScale3D(FVector(High * .01, High * .0125, 1.));
    auto* Look = UMaterialInstanceDynamic::Create(SmokeMaterial, Bank);
    // The drawing is mirrored for half of all seeds. Pick one whose crest rolls toward the middle.
    const bool bRight = Aside < 0.;
    float Seed = FMath::FRand();
    while ((FMath::Frac(Seed * 7.3f) > .5f) != bRight) Seed = FMath::FRand();
    Look->SetScalarParameterValue(TEXT("Seed"), Seed);
    Look->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds() + .1f + FMath::FRandRange(0.f, .3f));
    Look->SetScalarParameterValue(TEXT("Life"), FMath::FRandRange(3.f, 3.9f));
    Look->SetScalarParameterValue(TEXT("Ice"), bIce ? 1.f : 0.f);
    Bank->SetMaterial(0, Look);
    Bank->RegisterComponent();
    Smoke.Add(Bank);
  }
}
