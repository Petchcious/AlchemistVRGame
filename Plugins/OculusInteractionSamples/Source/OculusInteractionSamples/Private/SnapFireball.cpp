#include "SnapFireball.h"
#include "AlchemyWall.h"
#include "WallSpike.h"
#include "StonePrison.h"
#include "FireSentry.h"
#include "FinisherWave.h"
#include "GroundFire.h"
#include "BigBlast.h"
#include "InventoryItemActor.h"
#include "TunnelMood.h"
#include "Camera/PlayerCameraManager.h"
#include "IsdkSamplePawnClass.h"

#include "Components/AudioComponent.h"
#include "Components/MaterialBillboardComponent.h"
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

// Small pitch changes keep repeated snaps from sounding identical.
float VaryPitch()
{
  return FMath::FRandRange(.92f, 1.08f);
}

// Plays a loop that dies down over Seconds.
void PlayFading(USoundBase* Sound, USceneComponent* Parent, float Volume, float Seconds)
{
  if (auto* Audio = UGameplayStatics::SpawnSoundAttached(Sound, Parent, NAME_None, FVector::ZeroVector,
      EAttachLocation::KeepRelativeOffset, true, Volume, VaryPitch()))
  {
    Audio->FadeOut(Seconds, 0.f);
  }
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

static void StartLook(UStaticMeshComponent& Mesh, bool bIce)
{
  if (auto* Look = Mesh.CreateDynamicMaterialInstance(0))
  {
    Look->SetScalarParameterValue(TEXT("Born"), Mesh.GetWorld()->GetTimeSeconds());
    Look->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
    Look->SetScalarParameterValue(TEXT("Ice"), bIce ? 1.f : 0.f);
  }
}

ABlastCloud::ABlastCloud()
{
  PrimaryActorTick.bCanEverTick = true;
  PrimaryActorTick.TickInterval = 1.f / 30.f;
  Cloud = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlastFrames"));
  SetRootComponent(Cloud);
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Frames(TEXT("/Game/Gloves/M_BlastFrames.M_BlastFrames"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Burn(TEXT("/Game/Gloves/M_BlastScorch.M_BlastScorch"));
  Scorch = Burn.Object;
  static ConstructorHelpers::FObjectFinder<USoundBase> Embers(TEXT("/Game/Gloves/FireSFX/S_FireAmbientBurnLoop.S_FireAmbientBurnLoop"));
  Smoulder = Embers.Object;
  Cloud->SetStaticMesh(Plane.Object);
  Cloud->SetMaterial(0, Frames.Object);
  Cloud->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Cloud->SetCastShadow(false);
  Cloud->SetTranslucentSortPriority(3);
}

void ABlastCloud::FaceView()
{
  auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
  if (!Camera) return;
  const FVector ToEye = Camera->GetCameraLocation() - GetActorLocation();
  if (ToEye.SizeSquared() > 1.)
  {
    SetActorRotation(FRotationMatrix::MakeFromZX(ToEye, FVector::UpVector).ToQuat());
  }
}

void ABlastCloud::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  FaceView();
}

void ABlastCloud::Init(float Diameter, bool bIce)
{
  const FVector Origin = GetActorLocation();
  SetLifeSpan(3.8f);
  StartLook(*Cloud, bIce);
  if (const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
  {
    const float Distance = FVector::Distance(Camera->GetCameraLocation(), Origin);
    Cloud->SetWorldScale3D(FVector(FMath::Min(Diameter, Distance*1.55f)/100.f));
  }
  else
  {
    Cloud->SetWorldScale3D(FVector(Diameter/100.f));
  }
  SetActorLocation(Origin + FVector::UpVector * (Cloud->GetComponentScale().X * 12.));
  FaceView();
  MarkFloor(*GetWorld(), Origin, Diameter, bIce);
}

void ABlastCloud::MarkFloor(UWorld& World, const FVector& Origin, float Diameter, bool bIce)
{
  const auto& Assets = *GetDefault<ABlastCloud>();
  // Only mark stable ground. A shattered wall or a ragdoll must not carry the stain.
  FHitResult Floor;
  if (!Assets.Scorch || !World.LineTraceSingleByObjectType(Floor, Origin + FVector::UpVector * 18.,
      Origin - FVector::UpVector * 360., FCollisionObjectQueryParams(ECC_WorldStatic)) ||
      Floor.ImpactNormal.Z < .72 || Cast<AAlchemyWall>(Floor.GetActor())) return;
  if (AActor* Mark = SpawnFlash(World, Floor.ImpactPoint + Floor.ImpactNormal * .6, 10.f))
  {
    auto* Patch = NewObject<UStaticMeshComponent>(Mark);
    Patch->SetupAttachment(Mark->GetRootComponent());
    Patch->SetStaticMesh(Assets.Cloud->GetStaticMesh());
    Patch->SetMaterial(0, Assets.Scorch);
    Patch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Patch->SetCastShadow(false);
    Patch->SetRelativeRotation(FRotationMatrix::MakeFromZ(Floor.ImpactNormal).ToQuat());
    Patch->SetRelativeScale3D(FVector(Diameter * .006));
    Patch->RegisterComponent();
    StartLook(*Patch, bIce);
    PlayFading(Assets.Smoulder, Patch, .45f, 6.f);
  }
}

void ASnapFireball::SpawnCloud(FVector Center, float Diameter)
{
  if (auto* Cloud = GetWorld()->SpawnActor<ABlastCloud>(Center, FRotator::ZeroRotator))
  {
    Cloud->Init(Diameter, ArcData.G > .5f);
  }
}

ASnapFireball::ASnapFireball()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FireOrigin")));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlameAsset(
      TEXT("/Game/Gloves/M_SnapFire.M_SnapFire"));
  Fire = FlameAsset.Object;
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> BlueAsset(TEXT("/Game/Gloves/M_SnapFireBlue.M_SnapFireBlue"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> ArcAsset(TEXT("/Game/Gloves/M_FlashFilament.M_FlashFilament"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
  BlueFire = BlueAsset.Object;
  Arc = ArcAsset.Object;
  Plane = PlaneAsset.Object;
  static ConstructorHelpers::FObjectFinder<USoundBase> Blast(TEXT("/Game/Gloves/FireSFX/S_FireExplosionBlastClip.S_FireExplosionBlastClip"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Medium(TEXT("/Game/Gloves/FireSFX/S_FireExplosionMedium02.S_FireExplosionMedium02"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Heavy(TEXT("/Game/Gloves/FireSFX/S_FireExplosionHeavy01.S_FireExplosionHeavy01"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Massive(TEXT("/Game/Gloves/FireSFX/S_FireExplosionMassiveClip.S_FireExplosionMassiveClip"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Jet(TEXT("/Game/Gloves/FireSFX/S_FireJetRoarLoop.S_FireJetRoarLoop"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Whoosh(TEXT("/Game/Gloves/FireSFX/S_FireWhooshThrow01.S_FireWhooshThrow01"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Roar(TEXT("/Game/Gloves/FireSFX/S_FireRoarInfernoLoopClip.S_FireRoarInfernoLoopClip"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Flare(TEXT("/Game/Gloves/FireSFX/S_FireIgniteFlare01.S_FireIgniteFlare01"));
  BlastSounds = {Blast.Object, Medium.Object};
  EruptSound = Heavy.Object;
  FinisherSound = Massive.Object;
  PillarSound = Jet.Object;
  WhooshSound = Whoosh.Object;
  RoarSound = Roar.Object;
  ChargeSound = Flare.Object;
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> PillarAsset(TEXT("/Game/Gloves/M_PlatformPillar.M_PlatformPillar"));
  Pillar = PillarAsset.Object;
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> ImpactAsset(TEXT("/Game/Gloves/M_CrossImpact.M_CrossImpact"));
  ImpactMaterial = ImpactAsset.Object;
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> NovaAsset(TEXT("/Game/Gloves/M_SnapNova.M_SnapNova"));
  NovaMaterial = NovaAsset.Object;
}

void ASnapFireball::Charge(AActor& Source)
{
  if (AActor* Flash = SpawnFlash(*Source.GetWorld(), Source.GetActorLocation(), 1.f))
  {
    AddFireSprite(*Flash, GetDefault<ASnapFireball>()->Fire, Source.GetActorForwardVector() * 32.,
                  56.f, 1.f, false);
    UGameplayStatics::PlaySoundAtLocation(Flash, GetDefault<ASnapFireball>()->ChargeSound,
        Source.GetActorLocation(), .9f, VaryPitch());
  }
}

void ASnapFireball::BeginPlay()
{
  Super::BeginPlay();
  if (bSulfur)
  {
    return;  // Only drives the chain; Tick spawns every effect.
  }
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
    ArcInstance->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds());
    ArcInstance->SetScalarParameterValue(TEXT("Ice"), ArcData.G);
    ArcInstance->SetScalarParameterValue(TEXT("Seed"), ArcData.B);
    TrailStart = GetActorLocation();
    Ribbon = CreateTrail();
  }
  if (AActor* Flash = SpawnFlash(*GetWorld(), GetActorLocation(), 0.24f))
  {
    AddFireSprite(*Flash, Fire, FVector::ZeroVector, 13.0f * Power, 0.24f, true);
  }
  AddFireSprite(*this, Fire, FVector::ZeroVector, (ArcInstance ? 7.f : 32.f) * Power, GetFlightDuration(), false);

  // Snap shots stay silent in flight: only the snap and the blast are heard.
  if (!bSnapArc)
  {
    UGameplayStatics::SpawnSoundAttached(WhooshSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
        EAttachLocation::KeepRelativeOffset, false, bHostile ? .8f : .7f, VaryPitch(), bHostile ? 0.f : .15f);
  }
  if (bHostile)
  {
    // A steady roar lets the player hear where an enemy shot is coming from.
    UGameplayStatics::SpawnSoundAttached(RoarSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
        EAttachLocation::KeepRelativeOffset, true, .55f, VaryPitch());
  }
}

UStaticMeshComponent* ASnapFireball::CreateTrail()
{
  auto* Trail = NewObject<UStaticMeshComponent>(this);
  Trail->SetupAttachment(GetRootComponent());
  Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Trail->SetCastShadow(false);
  Trail->SetStaticMesh(Plane);
  Trail->SetMaterial(0, ArcInstance);
  Trail->SetVisibility(false);
  Trail->RegisterComponent();
  return Trail;
}

void ASnapFireball::LockOn(const FBarrageMark& Mark, FVector From, float InVolume)
{
  Lock = Mark;
  Volume = InVolume;
  FVector Point;
  if (FMarkQueue::Locate(Lock, Point))
  {
    // Marks reach further than a free shot. Leave room for a target that walks away.
    ExtraFlightTime = FMath::Max(0.f, float(FVector::Distance(From, Point) + 200.) / GetFlightSpeed() - GetFlightDuration());
  }
}

void ASnapFireball::FollowMark()
{
  if (Lock.Actor.IsExplicitlyNull())
  {
    return;
  }
  FVector Point;
  if (!FMarkQueue::Locate(Lock, Point))
  {
    // Someone else got it first. Fly on as a plain shot.
    Lock = {};
    bPaired = false;
    return;
  }
  const FVector Way = Point - GetActorLocation();
  if (Way.Size() > 30.)
  {
    SetActorRotation(Way.Rotation());
  }
}

void ASnapFireball::BeginFinish(FVector Center, FVector Front)
{
  // Hold only the projectile, never the VR camera or the simulation.
  SetActorHiddenInGame(true);
  SetActorLocation(Center);
  FinishDelay = ABigBlast::WindUp;
  // Leftover fire of the last hit would light up the dark frame.
  for (TActorIterator<AGroundFire> It(GetWorld()); It; ++It)
  {
    if (FVector::Dist2D(It->GetActorLocation(), Center) < 150.) It->Destroy();
  }
  bBigBlast = ABigBlast::Raise(*GetWorld(), Center, ArcData.G > .5f, FinishDelay) != nullptr;
  if (!bBigBlast)
  {
    ImpactFrame(Front, 460.f);
  }
}

bool ASnapFireball::JoinSnap(FVector OtherHand)
{
  if (!bSnapArc || bPaired || bHostile || FinishDelay > 0.f || IsActorBeingDestroyed()) return false;
  const FVector Here = GetActorLocation();
  const FVector Forward = GetActorForwardVector();
  FCollisionQueryParams Query(SCENE_QUERY_STAT(MergeSight), false, this);
  if (GetOwner()) Query.AddIgnoredActor(GetOwner());
  FHitResult Target;
  AimPoint = Here + Forward * ((GetFlightDuration()-FlightTime)*GetFlightSpeed());
  if (GetWorld()->LineTraceSingleByChannel(Target, Here, AimPoint, ECC_Visibility, Query))
  {
    AimPoint = Target.ImpactPoint;
  }
  // Never rewind the first shot. Aim both ribbons at a shared point ahead of it.
  const double Range = FVector::Distance(Here, AimPoint);
  const double Ahead = FMath::Min(145., Range * .46);
  const FVector Lateral = FVector::VectorPlaneProject(OtherHand-Here, Forward);
  JoinPoint = Here + Forward*Ahead + Lateral*.5*FMath::Clamp(Range/240.,0.,1.);
  if (GetWorld()->LineTraceTestByChannel(OtherHand, JoinPoint, ECC_Visibility, Query))
  {
    return false;
  }
  SecondOrigin = OtherHand;
  JoinStart = FlightTime;
  JoinEnd = FlightTime + .072f;
  ExtraFlightTime += FMath::Max(0.f, JoinEnd - JoinStart - float(Ahead)/GetFlightSpeed());
  bPaired = true;
  if (ArcInstance)
  {
    SecondTrail = CreateTrail();
    if (AActor* Spark = SpawnFlash(*GetWorld(), OtherHand, .18f))
      AddFireSprite(*Spark, Fire, FVector::ZeroVector, 13.f, .18f, true);
  }
  return true;
}

void ASnapFireball::DrawTrail(UStaticMeshComponent* Trail, FVector From, FVector To)
{
  const FVector Delta = To - From;
  const float Length = Delta.Size();
  if (Length < .01f) { Trail->SetVisibility(false); return; }
  const FVector Mid = (From + To)*.5;
  const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
  const FVector Eye = Camera ? Camera->GetCameraLocation()-Mid : FVector::UpVector;
  const FQuat Rotation = FRotationMatrix::MakeFromXZ(Delta.GetSafeNormal(),Eye.GetSafeNormal()).ToQuat();
  Trail->SetWorldTransform(FTransform(Rotation,Mid,FVector(Length*.01f,FMath::Min(.82f,Length*.006f),1)));
  Trail->SetVisibility(true);
}

void ASnapFireball::UpdateArc()
{
  const FVector Tip = GetActorLocation();
  const FVector ToStart = (TrailStart-Tip).GetClampedToMaxSize(245.);
  DrawTrail(Ribbon,Tip+ToStart,Tip);
  if (SecondTrail && JoinEnd > JoinStart)
  {
    const float Alpha = FMath::Clamp((FlightTime-JoinStart)/(JoinEnd-JoinStart),0.f,1.f);
    DrawTrail(SecondTrail,SecondOrigin,FMath::Lerp(SecondOrigin,JoinPoint,Alpha));
  }
}
float ASnapFireball::GetFlightDuration() const
{
  if (bSnapArc && !bHostile) return FlightDuration * .5f + ExtraFlightTime;
  return bHostile ? 3.f : FlightDuration * (1.0f + 0.4f * (Power - 1.0f));
}

float ASnapFireball::GetFlightSpeed() const
{
  if (bSnapArc && !bHostile) return FlightSpeed * 2.f;
  return bHostile ? 425.f : FlightSpeed / FMath::Sqrt(Power);
}

void ASnapFireball::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  if (bSulfur)
  {
    SulfurAge += DeltaSeconds;
    constexpr int32 LastStep = 7;
    while (SulfurSteps < LastStep && SulfurAge >= SulfurDelay + SulfurSteps * .085f)
    {
      SulfurStep(SulfurSteps++);
    }
    if (SulfurSteps >= LastStep)
    {
      Destroy();
    }
    return;
  }
  if (FinishDelay > 0.f)
  {
    FinishDelay -= DeltaSeconds;
    if (FinishDelay <= 0.f)
    {
      const FVector Front = GetActorLocation() - GetActorForwardVector() * 46.;
      if (!bBigBlast)
      {
        ImpactFrame(Front, 1050.f, true);
      }
      Erupt(GetActorLocation(), true, bBigBlast);
      if (auto* Victim = FinisherTarget.Get())
      {
        Victim->PulseFirelight(Front, ArcData.G > .5f, true);
        Victim->LaunchRagdoll(GetActorForwardVector());
      }
      Destroy();
    }
    return;
  }
  const float Duration = GetFlightDuration();
  const bool bJoining = JoinEnd > 0.f;
  if (!bJoining)
  {
    FollowMark();
  }
  const float Step = FMath::Min(DeltaSeconds, (bJoining ? JoinEnd : Duration) - FlightTime);
  const FVector Start = GetActorLocation();
  const FVector End = bJoining ? FMath::Lerp(Start, JoinPoint, FMath::Min(1.f, Step/(JoinEnd-FlightTime)))
                              : Start + GetActorForwardVector() * GetFlightSpeed() * Step;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(SnapFireball), false, this);
  Query.AddIgnoredActor(GetOwner());
  if (const AActor* Marked = Lock.Actor.Get())
  {
    // Slip past other targets. Walls still stop the shot.
    for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It)
    {
      if (*It != Marked) Query.AddIgnoredActor(*It);
    }
    for (TActorIterator<AInventoryItemActor> It(GetWorld()); It; ++It)
    {
      if (*It != Marked) Query.AddIgnoredActor(*It);
    }
  }
  FHitResult Hit;
  // Sweep the full frame distance so fast shots also hit thin surfaces.
  if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility,
                                       FCollisionShape::MakeSphere(6.0f * Power), Query))
  {
    // A snap on the exposed head counts as a hit on the same prison.
    auto* Captive=Cast<AFireSentry>(Hit.GetActor());
    auto* Cage=Captive ? Captive->GetPrison() : Cast<AStonePrison>(Hit.GetActor());
    if (Cage && bSnapArc && !bHostile)
    {
      Cage->Shatter(Hit);
      if (!DetonateSulfur(*this,Hit.ImpactPoint,45.f))
      {
        if (bPaired)
        {
          BeginFinish(Hit.ImpactPoint,Hit.ImpactPoint-GetActorForwardVector()*12.);
          return;
        }
        PlayExplosion(*this,Hit,this);
        ATunnelMood::Shake(*GetWorld(),Hit.ImpactPoint,.8f);
      }
      Destroy();
      return;
    }
    if (!bHostile && DetonateSulfur(*this, Hit.ImpactPoint, 45.f))
    {
      if (auto* Spike = Cast<AWallSpike>(Hit.GetActor()); bSnapArc && Spike) Spike->Shatter(Hit, true);
      Destroy();
      return;
    }
    auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
    auto* Spike = Cast<AWallSpike>(Hit.GetActor());
    auto* Enemy = Cast<AFireSentry>(Hit.GetActor());
    if (bHostile && Wall) Wall->AbsorbShot(GetOwner());
    if (Enemy && !bHostile) Enemy->Ignite(Fire);
    if (Enemy && bSnapArc && !bHostile)
    {
      const FVector Center = Enemy->GetActorLocation();
      const bool bFinal = Enemy->RegisterSnap(bPaired || Enemy->IsAirborne());
      Power = bFinal ? 1.f : .67f + .14f * Enemy->GetStacks();
      const FVector Front = Hit.ImpactPoint - GetActorForwardVector() * 12.;
      if (bFinal)
      {
        FinisherTarget = Enemy;
        BeginFinish(Center, Front);
        return;
      }
      ImpactFrame(Front, 235.f * Power);
    }
    if (Enemy && !bHostile)
    {
      const FVector Front = Hit.ImpactPoint - GetActorForwardVector() * 24.;
      Enemy->PulseFirelight(Front, ArcData.G > .5f, false);
      if (!bPaired)
      {
        // Fire climbs from the floor instead of bursting at the point of impact.
        const FVector Body = Enemy->GetActorLocation();
        AGroundFire::Raise(*GetWorld(), Body, Body - FVector::UpVector * 135., Power, ArcData.G > .5f);
        UGameplayStatics::PlaySoundAtLocation(this, BlastSounds[FMath::RandHelper(BlastSounds.Num())],
            Hit.ImpactPoint, .8f * Volume, VaryPitch());
        Destroy();
        return;
      }
    }
    const bool bPlatformHit = !bHostile && Wall && Wall->IsPlatform();
    if (bPaired && !bHostile)
    {
      if (Wall) Wall->Shatter(Hit);
      if (Spike) Spike->Shatter(Hit, true);
      BeginFinish(Hit.ImpactPoint + Hit.ImpactNormal * 3., Hit.ImpactPoint - GetActorForwardVector() * 12.);
      return;
    }
    if (bPlatformHit)
    {
      Erupt(Wall->GetActorLocation(), false);
    }
    else
    {
      PlayExplosion(*this, Hit, this);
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
    if (!bHostile && bSnapArc && Spike)
    {
      ATunnelMood::Shake(*GetWorld(), Hit.ImpactPoint, .75f);
      Spike->Shatter(Hit, true);
    }
    Destroy();
    return;
  }

  SetActorLocation(End);
  FlightTime += Step;
  if (bJoining && FlightTime >= JoinEnd - UE_SMALL_NUMBER)
  {
    SetActorRotation((AimPoint-End).Rotation());
  }
  if (!bJoining && SecondTrail && SecondTrail->IsVisible()) SecondTrail->SetVisibility(false);
  if (ArcInstance)
  {
    UpdateArc();
  }
  if (bJoining && FlightTime >= JoinEnd - UE_SMALL_NUMBER)
  {
    JoinEnd = 0.f;
    TrailStart = End;
    if (AActor* Spark = SpawnFlash(*GetWorld(), End, .115f))
    {
      AddFireSprite(*Spark, Fire, FVector::ZeroVector, 23.f, .115f, true);
    }
  }
  if (FlightTime >= Duration)
  {
    Destroy();
  }
}

void ASnapFireball::ImpactFrame(FVector Center, float Size, bool bNova)
{
  UMaterialInterface* Effect = bNova ? NovaMaterial.Get() : ImpactMaterial.Get();
  if (!Effect || !Plane)
  {
    return;
  }
  if (auto* Flash = SpawnFlash(*GetWorld(), Center, bNova ? .78f : .45f))
  {
    auto* Star = NewObject<UStaticMeshComponent>(Flash);
    Star->SetupAttachment(Flash->GetRootComponent());
    Star->SetStaticMesh(Plane);
    Star->SetCastShadow(false);
    Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Star->SetTranslucentSortPriority(bNova ? 4 : 5);
    const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    const FVector ToEye = Camera ? Camera->GetCameraLocation() - Center : -GetActorForwardVector() * 600.;
    const float Limit = ToEye.Size() * (bNova ? 1.45f : .85f);
    Star->SetRelativeScale3D(FVector(FMath::Min(Size, Limit) / 100.f));
    Star->SetWorldRotation(FRotationMatrix::MakeFromZ(ToEye.GetSafeNormal(UE_SMALL_NUMBER, -GetActorForwardVector())).ToQuat());
    auto* Ink = UMaterialInstanceDynamic::Create(Effect, Star);
    Ink->SetScalarParameterValue(TEXT("Born"), GetWorld()->GetTimeSeconds());
    Ink->SetScalarParameterValue(TEXT("Ice"), ArcData.G);
    Star->SetMaterial(0, Ink);
    Star->RegisterComponent();
  }
}

void ASnapFireball::SpawnWave(FVector Center)
{
  FHitResult Floor;
  if (GetWorld()->LineTraceSingleByObjectType(Floor, Center, Center - FVector::UpVector * 360.,
      FCollisionObjectQueryParams(ECC_WorldStatic)) && Floor.ImpactNormal.Z >= .72 &&
      !Cast<AAlchemyWall>(Floor.GetActor()))
  {
    const FRotator Tilt = FRotationMatrix::MakeFromZ(Floor.ImpactNormal).Rotator();
    if (auto* Wave = GetWorld()->SpawnActor<AFinisherWave>(Floor.ImpactPoint + Floor.ImpactNormal * 1.5, Tilt))
    {
      Wave->Start(ArcData.G > .5f);
    }
  }
}

bool ASnapFireball::DetonateSulfur(AActor& Source, const FVector& Point, float Radius, float Delay)
{
  UWorld* World = Source.GetWorld();
  TArray<AInventoryItemActor*> Lumps;
  for (TActorIterator<AInventoryItemActor> It(World); It; ++It)
  {
    if (It->IsLooseExplosive() && FVector::Distance(It->GetActorLocation(), Point) <= Radius)
    {
      Lumps.Add(*It);
    }
  }
  Lumps.Sort([&Point](const AInventoryItemActor& A, const AInventoryItemActor& B)
  {
    return FVector::DistSquared(A.GetActorLocation(), Point) < FVector::DistSquared(B.GetActorLocation(), Point);
  });
  for (int32 Index = 0; Index < Lumps.Num(); ++Index)
  {
    const FTransform Where(Lumps[Index]->GetActorLocation());
    Lumps[Index]->Destroy();  // Spent at once, so no other blast can use it again.
    if (auto* Blast = World->SpawnActorDeferred<ASnapFireball>(StaticClass(), Where, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
      Blast->bSulfur = true;
      // One giant blast per chain. Further lumps add smaller eruptions.
      Blast->bGiant = Index == 0 && Delay <= 0.f;
      Blast->SulfurDelay = Delay + Index * .16f;
      Blast->FinishSpawning(Where);
    }
  }
  return !Lumps.IsEmpty();
}

void ASnapFireball::SetFlame(bool bBlue)
{
  ArcData.G = bBlue ? 1.f : 0.f;
  Fire = bBlue ? BlueFire : GetDefault<ASnapFireball>()->Fire;
}

void ASnapFireball::SulfurStep(int32 Step)
{
  const FVector Center = GetActorLocation() + FVector::UpVector * 45.;
  // Blue heart first, then gold and blue bursts around it.
  SetFlame(Step % 2 == 0);
  if (Step == 0)
  {
    bBigBlast = bGiant && ABigBlast::Raise(*GetWorld(), Center, true, ABigBlast::DarkSeconds) != nullptr;
    if (!bBigBlast)
    {
      ImpactFrame(Center, bGiant ? 1050.f : 560.f, true);
    }
    Erupt(Center, bGiant, bBigBlast);
    if (!bGiant)
    {
      SpawnWave(Center);
    }
    return;
  }
  if (Step == 1 && !bBigBlast)
  {
    ImpactFrame(Center, bGiant ? 720.f : 420.f, true);
    if (bGiant)
    {
      SpawnCloud(Center + FVector::UpVector * 60., 680.f);
    }
  }
  const FVector Out = FRotator(0, Step * 137.5f, 0).Vector() * (bGiant ? 130. + 24. * Step : 110.);
  FVector Spot = Center + Out;
  FHitResult Block;
  if (GetWorld()->LineTraceSingleByObjectType(Block, Center, Spot, FCollisionObjectQueryParams(ECC_WorldStatic)))
  {
    Spot = Block.ImpactPoint + Block.ImpactNormal * 15.;
  }
  if (AActor* Flash = SpawnFlash(*GetWorld(), Spot, .62f))
  {
    AddFireSprite(*Flash, Fire, FVector::ZeroVector, bGiant ? 230.f : 150.f, .6f, true);
    AddFireSprite(*Flash, Fire, FVector::UpVector * 30., bGiant ? 95.f : 60.f, .6f, false);
  }
  if (bGiant && Step % 2 == 0)
  {
    UGameplayStatics::PlaySoundAtLocation(this, BlastSounds[Step / 2 % BlastSounds.Num()], Spot, .5f, VaryPitch());
  }
}

void ASnapFireball::Erupt(FVector Center, bool bFinisher, bool bDrawn)
{
  if (!bDrawn)
  {
    SpawnCloud(Center, bFinisher ? 970.f : 630.f);
  }
  if (bFinisher)
  {
    SpawnWave(Center);
  }
  ATunnelMood::Shake(*GetWorld(), Center, bFinisher ? 1.f : .75f);
  DetonateSulfur(*this, Center, 480.f, .16f);
  // The finisher keeps the clip's own explosion at its original pitch.
  UGameplayStatics::PlaySoundAtLocation(this, bFinisher ? FinisherSound : EruptSound, Center,
      (bFinisher ? 1.f : .9f) * Volume, bFinisher ? 1.f : VaryPitch());
  if (bDrawn)
  {
    return;
  }
  AActor* Flash = SpawnFlash(*GetWorld(), Center, bFinisher ? 1.65f : 1.15f);
  if (!Flash)
  {
    return;
  }
  if (bFinisher)
  {
    AddFireSprite(*Flash, Fire, FVector(0,0,270), 305.f, 1.55f, false);
  }
  else
  {
    PlayFading(PillarSound, Flash->GetRootComponent(), .6f, 1.1f);
  }
  AddFireSprite(*Flash, Fire, FVector(0,0,65), bFinisher ? 520.f : 335.f, .68f, true);
  AddFireSprite(*Flash, Fire, FVector(0,0,120), 210.f, .92f, false);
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
      const double Height = bFinisher ? 1250. : 820.;
      Sheet->SetRelativeTransform(FTransform(FRotator(90,Yaw,0), FVector(0,0,Height*.5),
          FVector(Height/100., bFinisher ? 7.2 : 4.6, 1)));
      Sheet->RegisterComponent();
    }
  }
}

void ASnapFireball::PlayExplosion(AActor& Source, const FHitResult& Hit, const ASnapFireball* Shot)
{
  const auto& FX = Shot ? *Shot : *GetDefault<ASnapFireball>();
  if (!Shot)
  {
    ATunnelMood::Shake(*Source.GetWorld(), Hit.ImpactPoint, .75f);  // Chained spikes.
  }
  if (Shot && Shot->bSnapArc && !Shot->bHostile)
  {
    // A snap close above the ground bursts from the floor, like a hit on a body.
    FHitResult Floor;
    const FVector Spot = Hit.ImpactPoint + Hit.ImpactNormal * 45.;
    if (Source.GetWorld()->LineTraceSingleByObjectType(Floor, Spot, Spot - FVector::UpVector * 170.,
        FCollisionObjectQueryParams(ECC_WorldStatic)) && Floor.ImpactNormal.Z >= .72 && !Cast<AAlchemyWall>(Floor.GetActor()))
    {
      AGroundFire::Raise(*Source.GetWorld(), Spot, Floor.ImpactPoint, .9f * FX.Power, FX.ArcData.G > .5f);
      UGameplayStatics::PlaySoundAtLocation(&Source, FX.BlastSounds[FMath::RandHelper(FX.BlastSounds.Num())],
          Hit.ImpactPoint, .8f * FX.Volume, VaryPitch());
      return;
    }
  }
  const FVector Center = Hit.ImpactPoint + Hit.ImpactNormal * 8.0f * FX.Power;
  if (auto* Cloud = Source.GetWorld()->SpawnActor<ABlastCloud>(Center, FRotator::ZeroRotator))
    Cloud->Init(320.f * FX.Power, FX.ArcData.G > .5f);
  if (AActor* Flash = SpawnFlash(*Source.GetWorld(), Center, 0.4f))
  {
    AddFireSprite(*Flash, FX.Fire, FVector::ZeroVector, 160.0f * FX.Power, 0.39f, true);
  }
  UGameplayStatics::PlaySoundAtLocation(&Source, FX.BlastSounds[FMath::RandHelper(FX.BlastSounds.Num())],
      Hit.ImpactPoint, .75f * FX.Volume, VaryPitch());
}
