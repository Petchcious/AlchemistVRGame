/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 * All rights reserved.
 *
 * Licensed under the Oculus SDK License Agreement (the "License");
 * you may not use the Oculus SDK except in compliance with the License,
 * which is provided at the time of installation or download, or which
 * otherwise accompanies this software in either electronic or hard copy form.
 *
 * You may obtain a copy of the License at
 *
 * https://developer.oculus.com/licenses/oculussdk/
 *
 * Unless required by applicable law or agreed to in writing, the Oculus SDK
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "IsdkSamplePawnClass.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "FireSentry.h"
#include "HandCover.h"
#include "GloveFX.h"
#include "SnapFireball.h"
#include "SnapBolt.h"
#include "SnapBarrage.h"
#include "AlchemyWall.h"
#include "AlchemyBreak.h"
#include "WallSpike.h"
#include "StonePrison.h"
#include "Components/SkinnedMeshComponent.h"
#include "Core/IsdkConditional.h"
#include "DataSources/IsdkIHandJoints.h"
#include "DataSources/IsdkIRootPose.h"
#include "EnhancedInputComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "FingerSnapGesture.h"
#include "IsdkHandMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Rig/IsdkHandRigComponent.h"
#include "Rig/IsdkTrackedDataSourceRigComponent.h"
#include "Sound/SoundBase.h"
#include "Engine/SkeletalMesh.h"
#include "VRMannequin.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "InventoryComponent.h"
#include "InventoryItemActor.h"
#include "InventoryItemDefinition.h"
#include "WristPouch.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarTunnelWaves(TEXT("Alchemy.TunnelWaves"), 0,
    TEXT("Set before starting FMATunnel. 0: continuous combat. 1: three waves and results."));

static TAutoConsoleVariable<int32> CVarGrabPull(TEXT("Alchemy.GrabPull"), 1,
    TEXT("1: grab and pull. 0: legacy directional fist walk. Both respect Alchemy.MoveHand."));

static TAutoConsoleVariable<int32> CVarMoveHand(TEXT("Alchemy.MoveHand"), 1,
    TEXT("Fist locomotion only. 0: off, 1: left, 2: right, 3: both. Punches and spells remain available."));

AIsdkSamplePawnClass::AIsdkSamplePawnClass()
{
  PrimaryActorTick.bCanEverTick = true;
  PrimaryActorTick.bStartWithTickEnabled = false;
  PrimaryActorTick.TickGroup = TG_PostUpdateWork;

  EnhancedInputComponent =
      CreateDefaultSubobject<UEnhancedInputComponent>("EnhancedInputComponent");
  InputComponent = EnhancedInputComponent;
  Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));
  Gloves = CreateDefaultSubobject<UGloveFX>(TEXT("Gloves"));
  Barrage = CreateDefaultSubobject<USnapBarrage>(TEXT("Barrage"));

  AutoPossessPlayer = EAutoReceiveInput::Player0;
}

AIsdkSamplePawnClass::~AIsdkSamplePawnClass() = default;

void AIsdkSamplePawnClass::BeginPlay()
{
  Super::BeginPlay();
  ASnapBolt::Warm(*GetWorld(), GetActorLocation());
  UIsdkConsoleParser::Init();
  UIsdkConsoleParser::RegisterListener(this);

  for (const TCHAR* ZoneName : {TEXT("HitLeftHand"), TEXT("HitRightHand"), TEXT("HitHead"), TEXT("HitBody")})
  {
    auto* Zone = NewObject<UCapsuleComponent>(this, FName(ZoneName));
    Zone->SetupAttachment(GetRootComponent());
    Zone->SetAbsolute(false, true, true);
    Zone->ComponentTags.Add(FName(ZoneName));
    Zone->SetGenerateOverlapEvents(false);
    Zone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Zone->SetCollisionObjectType(ECC_Pawn);
    Zone->SetCollisionResponseToAllChannels(ECR_Ignore);
    Zone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Zone->RegisterComponent();
    HitZones.Add(Zone);
  }

  FingerSnapSounds.Reset();
  for (const TCHAR* Path : {TEXT("/Game/Gloves/S_FingerSnap.S_FingerSnap"),
                            TEXT("/Game/Gloves/S_FingerSnapFMA.S_FingerSnapFMA")})
  {
    if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, Path))
    {
      FingerSnapSounds.Add(Sound);
    }
  }
  ClapSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Gloves/S_AlchemyClap.S_AlchemyClap"));
  // Optional until the inventory sounds exist; missing assets only mean silence.
  PouchOpenSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Inventory/S_PouchOpen.S_PouchOpen"), nullptr, LOAD_NoWarn | LOAD_Quiet);
  PouchStoreSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Inventory/S_PouchStore.S_PouchStore"), nullptr, LOAD_NoWarn | LOAD_Quiet);
  CircleMark = NewObject<UStaticMeshComponent>(this, TEXT("CircleMark"));
  CircleMark->SetupAttachment(GetRootComponent());
  CircleMark->SetUsingAbsoluteLocation(true);
  CircleMark->SetUsingAbsoluteRotation(true);
  CircleMark->SetUsingAbsoluteScale(true);
  CircleMark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  CircleMark->SetCastShadow(false);
  CircleMark->SetVisibility(false);
  CircleMark->RegisterComponent();
  auto* PlaneMesh = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
  auto* RingMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Inventory/MI_CircleGeneric.MI_CircleGeneric"));
  for (int32 I=0; I<2; ++I)
  {
    auto* Ring = NewObject<UStaticMeshComponent>(this);
    Ring->SetupAttachment(GetRootComponent());
    Ring->SetStaticMesh(PlaneMesh);
    Ring->SetMaterial(0,RingMaterial);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    Ring->SetOnlyOwnerSee(true);
    Ring->SetVisibility(false);
    Ring->RegisterComponent();
    GripRings.Add(Ring);
  }
  InitCastRings();
  if (Inventory)
  {
    FActorSpawnParameters PouchParams;
    PouchParams.Owner = this;
    Pouch = GetWorld()->SpawnActor<AWristPouch>(PouchParams);
    LoadStarterInventory();
    if (Pouch)
    {
      Pouch->Bind(Inventory);
    }
  }
  {
    TInlineComponentArray<UIsdkHandRigComponent*> HandRigs(this);
    for (UIsdkHandRigComponent* HandRig : HandRigs)
    {
      const UIsdkTrackedDataSourceRigComponent* Visuals = HandRig->GetVisuals();
      UIsdkHandMeshComponent* Mesh = Visuals ? Cast<UIsdkHandMeshComponent>(Visuals->GetTrackedVisual()) : nullptr;
      if (Mesh)
      {
        TrackedSnapHands.Add({Mesh, MakeUnique<FFingerSnapGesture>()});
      }
    }
    SetActorTickEnabled(true);
  }

  UMaterialInterface* GloveMaterial = LoadObject<UMaterialInterface>(
      nullptr, TEXT("/Game/Gloves/M_FlameGlove.M_FlameGlove"));
  if (GloveMaterial)
  {
    TInlineComponentArray<USkinnedMeshComponent*> SkinnedMeshes(this);
    for (USkinnedMeshComponent* Component : SkinnedMeshes)
    {
      const USkinnedAsset* Mesh = Component->GetSkinnedAsset();
      // The emblem is projected in the reference pose of these two SDK meshes.
      if (Mesh && (Mesh->GetFName() == TEXT("SK_OpenXRHand_Left") ||
                   Mesh->GetFName() == TEXT("SK_OpenXRHand_Right")))
      {
        Gloves->Bind(Mesh->GetFName() == TEXT("SK_OpenXRHand_Left") ? 0 : 1,
            Component->CreateDynamicMaterialInstance(0, GloveMaterial));
      }
    }
  }
}

void AIsdkSamplePawnClass::RefreshHealth()
{
  if (HealthLabel && WavePhase==EWavePhase::Off)
  {
    HealthLabel->SetTextRenderColor(Health <= 40.f ? FColor(255,65,45) : FColor(100,255,190));
    HealthLabel->SetText(FText::FromString(Health <= 0.f ? FString(TEXT("KO  |  Recovering"))
        : FString::Printf(TEXT("HP   %.0f / 100"), Health)));
  }
}

float AIsdkSamplePawnClass::TakeDamage(float Damage, const FDamageEvent& Event,
    AController* ControllerInstigator, AActor* Causer)
{
  if (Health <= 0.f || Damage <= 0.f || !CanBeDamaged())
  {
    return 0.f;
  }
  if (WavePhase!=EWavePhase::Off && (WavePhase!=EWavePhase::Fighting || !HasLiveEnemy())) return 0.f;
  const float Applied = FMath::Min(Health, Damage);
  Health -= Applied;
  if (Health <= 0.f)
  {
    RespawnDelay = 3.f;
  }
  RefreshHealth();
  Super::TakeDamage(Applied, Event, ControllerInstigator, Causer);
  return Applied;
}

void AIsdkSamplePawnClass::OnCounterHit()
{
  if (Health<=0.f) return;
  ComboTime = 4.5f;
  ComboHold = 0.f;
  AFireSentry* Closest = nullptr;
  for (auto& Entry : Sentries)
  {
    if (!IsValid(Entry.Get()) || Entry->IsDefeated() || Entry->IsAirborne() || Entry->IsImprisoned()) continue;
    if (!Closest || GetSquaredDistanceTo(Entry.Get()) < GetSquaredDistanceTo(Closest)) Closest = Entry.Get();
  }
  if (Closest)
  {
    Closest->Rush();
    for (auto& Entry : Sentries)
      if (IsValid(Entry.Get()) && Entry.Get()!=Closest) Entry->GiveSpace();
  }
}

void AIsdkSamplePawnClass::UpdateTraining(UCameraComponent* View, float DeltaSeconds)
{
  if (WavePhase!=EWavePhase::Off)
  {
    UpdateWaves(View,DeltaSeconds);
    return;
  }
  if (Health <= 0.f && (RespawnDelay -= DeltaSeconds) <= 0.f)
  {
    Health = 100.f;
    RefreshHealth();
  }
  Sentries.RemoveAll([](const auto& Entry) { return !IsValid(Entry.Get()); });
  if (!View || Sentries.Num() >= 3 || (TrainingDelay -= DeltaSeconds) > 0.f)
  {
    return;
  }
  TrainingDelay = 2.f;
  PopulateArena(View,FName(*UGameplayStatics::GetCurrentLevelName(this,true)));
}

void AIsdkSamplePawnClass::PopulateArena(UCameraComponent* View, FName LevelName)
{
  const bool bTunnel = LevelName==TEXT("FMATunnel");
  if (LevelName != TEXT("MyTestLevel") && !bTunnel)
  {
    return;
  }
  if (!HealthLabel)
  {
    HealthLabel = NewObject<UTextRenderComponent>(this, TEXT("TrainingHP"));
    HealthLabel->SetupAttachment(View);
    HealthLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HealthLabel->SetOnlyOwnerSee(true);
    HealthLabel->SetHorizontalAlignment(EHTA_Center);
    HealthLabel->SetWorldSize(3.4f);
    const FVector Offset(110,-34,-28);
    HealthLabel->SetRelativeLocationAndRotation(Offset, (-Offset).Rotation());
    HealthLabel->RegisterComponent();
    RefreshHealth();
    // Select once, so replenishing a practice target never starts an encounter.
    if (bTunnel && CVarTunnelWaves.GetValueOnGameThread()!=0)
    {
      WavePhase = EWavePhase::Ready;
      WaveDelay = 5.f;
      UpdateWaves(View,0.f);
      return;
    }
  }
  const FVector Start = View->GetComponentLocation() - FVector::UpVector * 28.;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(SentryPlacement), false, this);
  for (float Yaw : {0.f, 21.f, -21.f, 42.f, -42.f, 63.f, -63.f})
  {
    const FVector Direction = FRotator(0, View->GetComponentRotation().Yaw + Yaw, 0).Vector();
    const FVector Point = Start + Direction * 600.;
    if (!GetWorld()->SweepTestByChannel(Start, Point, FQuat::Identity, ECC_Visibility,
        FCollisionShape::MakeSphere(55.f), Query))
    {
      FActorSpawnParameters Params;
      Params.Owner = this;
      FHitResult Floor;
      if (!GetWorld()->LineTraceSingleByChannel(Floor, Point, Point - FVector::UpVector * 400.,
          ECC_Visibility, Query) || Floor.ImpactNormal.Z < .8 || Cast<AAlchemyWall>(Floor.GetActor()) ||
          Cast<AWallSpike>(Floor.GetActor()) || Cast<AStonePrison>(Floor.GetActor()) || Cast<AFireSentry>(Floor.GetActor()))
      {
        continue;
      }
      const FVector Chest = Floor.ImpactPoint + FVector::UpVector * 135.;
      if (GetWorld()->OverlapBlockingTestByChannel(Chest - FVector::UpVector * 41., FQuat::Identity,
          ECC_Visibility, FCollisionShape::MakeCapsule(32.f, 92.f), Query)) continue;
      if (auto* Enemy = GetWorld()->SpawnActor<AFireSentry>(Chest, (-Direction).Rotation(), Params))
      {
        if (bTunnel) Enemy->StartVolley(3.f+.22f*Sentries.Num(),6.f);
        else Enemy->Stagger(Sentries.Num());
        Sentries.Add(Enemy);
        if (Sentries.Num() >= 3) break;
      }
    }
  }
}

void AIsdkSamplePawnClass::UpdateHitZones(const UCameraComponent* View)
{
  // Query-only targets. Our own locomotion, touch and projectile traces ignore this pawn.
  for (int32 Index = 0; Index < HitZones.Num(); ++Index)
  {
    UCapsuleComponent* Zone = HitZones[Index];
    if (!View || (Index < 2 && !InventoryHands[Index].bTracked))
    {
      Zone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      continue;
    }
    FVector Center = View->GetComponentLocation();
    FQuat Rotation = FQuat::Identity;
    float Radius = 12.f;
    float HalfHeight = Radius;
    if (Index < 2)
    {
      const FInventoryHand& Hand = InventoryHands[Index];
      const FVector Axis = (Hand.Palm - Hand.Wrist).GetSafeNormal();
      Center = Hand.Palm + Axis * 2.;
      Rotation = FRotationMatrix::MakeFromZ(Axis).ToQuat();
      Radius = 5.f;
      HalfHeight = 9.f;
    }
    else if (Index == 3)
    {
      const FVector Feet = Body && Body->GetSkinnedAsset() ? Body->GetComponentLocation()
          : Center - FVector::UpVector * 168.;
      Radius = 19.f;
      HalfHeight = FMath::Max(Radius, float(Center.Z - Feet.Z - 12.) * .5f);
      Center = Feet + FVector::UpVector * HalfHeight;
    }
    Zone->SetCapsuleSize(Radius, HalfHeight, false);
    Zone->SetWorldLocationAndRotation(Center, Rotation);
    Zone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
  }
}

bool AIsdkSamplePawnClass::FindSulfurAim(const FVector& Eye, const FVector& Look, const FVector& From,
    FVector& Target) const
{
  double Best = FMath::Cos(FMath::DegreesToRadians(6.));
  bool bFound = false;
  for (TActorIterator<AInventoryItemActor> It(GetWorld()); It; ++It)
  {
    // Slightly above the middle, so the shot does not scrape the floor first.
    const FVector Lump = It->GetActorLocation() + FVector::UpVector * 5.;
    const double Facing = FVector::DotProduct((Lump - Eye).GetSafeNormal(), Look);
    if (!It->IsLooseExplosive() || Facing < Best || FVector::Distance(From, Lump) > 880.)
    {
      continue;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SulfurSight), false, this);
    Query.AddIgnoredActor(*It);
    if (!GetWorld()->LineTraceTestByChannel(Eye, Lump, ECC_Visibility, Query))
    {
      Best = Facing;
      Target = Lump;
      bFound = true;
    }
  }
  return bFound;
}

bool AIsdkSamplePawnClass::TrySnap(FVector SnapLocation, bool bLeft)
{
  if (HasResult() || Barrage->IsPointing(bLeft ? 0 : 1))
  {
    return false;  // This hand is busy aiming.
  }
  Barrage->BlockAfterSnap(bLeft ? 0 : 1);
  if (!Gloves->Snap(bLeft ? 0 : 1, SnapLocation))
  {
    return false;
  }
  if (!FingerSnapSounds.IsEmpty())
  {
    UGameplayStatics::PlaySoundAtLocation(this, FingerSnapSounds[FMath::RandHelper(FingerSnapSounds.Num())], SnapLocation);
  }
  if (SnapAtMarks(SnapLocation, bLeft))
  {
    return true;
  }
  const UCameraComponent* Camera = FindComponentByClass<UCameraComponent>();
  FRotator Aim = Camera ? Camera->GetComponentRotation() : GetViewRotation();
  if (Camera)
  {
    const FVector Eye = Camera->GetComponentLocation();
    FHitResult Target;
    FVector Lump;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SnapSight), false, this);
    // Follow the pinned torso rather than the defeated sentry's old root.
    double BestDot=.94;
    FVector PinAim=FVector::ZeroVector;
    for (const auto& Entry : Sentries)
    {
      FVector Point;
      if (!IsValid(Entry.Get()) || !Entry->GetPinnedSnapPoint(Point)) continue;
      const double Score=FVector::DotProduct((Point-Eye).GetSafeNormal(),Aim.Vector());
      if (Score<=BestDot || !GetWorld()->LineTraceSingleByChannel(Target,Eye,Point,ECC_Visibility,Query) ||
          Target.GetActor()!=Entry.Get() ||
          !GetWorld()->LineTraceSingleByChannel(Target,SnapLocation,Point,ECC_Visibility,Query) ||
          Target.GetActor()!=Entry.Get()) continue;
      BestDot=Score;
      PinAim=Point-SnapLocation;
    }
    if (!PinAim.IsNearlyZero())
    {
      LaunchSnap(FTransform(PinAim.Rotation(),SnapLocation),bLeft,float(PinAim.Size()));
      return true;
    }
    // Keep explicit barrage marks first. Assist only visible airborne targets near gaze.
    for (auto& Entry : Sentries)
    {
      if (!IsValid(Entry.Get()) || !Entry->IsAirborne() || Entry->IsDefeated()) continue;
      const FVector Chest = Entry->GetActorLocation();
      if (FVector::DotProduct((Chest-Eye).GetSafeNormal(),Aim.Vector()) < .80) continue;
      if (GetWorld()->LineTraceSingleByChannel(Target,SnapLocation,Chest,ECC_Visibility,Query)
          && Target.GetActor()==Entry.Get() && LaunchAtMark({Entry.Get(),FVector::ZeroVector},SnapLocation,false,1.f))
        return true;
    }
    if (GetWorld()->LineTraceSingleByChannel(Target, Eye, Eye + Aim.Vector() * 950., ECC_Visibility, Query)
        && (Cast<AFireSentry>(Target.GetActor()) || Cast<AStonePrison>(Target.GetActor())) &&
        FVector::DotProduct(Target.ImpactPoint - SnapLocation, Aim.Vector()) > 0.)
    {
      Aim = (Target.ImpactPoint - SnapLocation).Rotation();
    }
    else if (FindSulfurAim(Eye, Aim.Vector(), SnapLocation, Lump))
    {
      Aim = (Lump - SnapLocation).Rotation();
    }
  }
  LaunchSnap(FTransform(Aim, SnapLocation), bLeft);
  return true;
}

ASnapFireball* AIsdkSamplePawnClass::LaunchAtMark(const FBarrageMark& Mark, const FVector& From, bool bFinisher, float Volume)
{
  FVector Point;
  if (!FMarkQueue::Locate(Mark, Point))
  {
    return nullptr;
  }
  const FTransform Shot((Point - From).Rotation(), From);
  auto* Spark = GetWorld()->SpawnActorDeferred<ASnapFireball>(
      ASnapFireball::StaticClass(), Shot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
  if (Spark)
  {
    Spark->EnableSnapArc(bFinisher);
    Spark->LockOn(Mark, From, Volume);
    Spark->FinishSpawning(Shot);
  }
  return Spark;
}

bool AIsdkSamplePawnClass::SnapAtMarks(const FVector& From, bool bLeft)
{
  const double Now = GetWorld()->GetTimeSeconds();
  FMarkQueue& Queue = Barrage->GetQueue();
  if (bLeft != bVolleyLeft && Now <= VolleyUntil)
  {
    const TArray<FBarrageMark> Marks = Queue.PopAll();
    if (!Marks.IsEmpty())
    {
      VolleyUntil = 0.;
      RecentSnap.Reset();
      for (int32 Index = 0; Index < Marks.Num(); ++Index)
      {
        // Only the last mark on each enemy is the finisher; the ones before it feed the meter.
        bool bLast = Marks[Index].Actor->IsA<AFireSentry>();
        for (int32 Later = Index + 1; Later < Marks.Num(); ++Later)
        {
          bLast &= Marks[Later].Actor != Marks[Index].Actor;
        }
        Volley.Add({Marks[Index].Actor, Marks[Index].LocalOffset, From, .03f * Index, bLast});
      }
      return true;
    }
  }
  FBarrageMark Mark;
  if (!Queue.Pop(Mark))
  {
    return false;
  }
  RecentSnap = LaunchAtMark(Mark, From, false, 1.f);
  PendingUntil = Now + .15;
  VolleyUntil = Now + .18;
  bPendingLeft = bVolleyLeft = bLeft;
  return true;
}

void AIsdkSamplePawnClass::UpdateBarrage(float DeltaSeconds)
{
  if (Health <= 0.f || bPalmsTogether)
  {
    Barrage->Clear();
  }
  else if (bPouchOpen)
  {
    // The marks wait while the player looks for an item, with full time left afterwards.
    Barrage->StopAiming();
    Barrage->GetQueue().Refresh();
  }
  if (Health <= 0.f)
  {
    Volley.Reset();
  }
  const UCameraComponent* Camera = FindComponentByClass<UCameraComponent>();
  Barrage->UpdateMarks(Camera ? Camera->GetComponentLocation() : GetPawnViewLocation(), DeltaSeconds);
  for (FVolleyShot& Shot : Volley)
  {
    Shot.Delay -= DeltaSeconds;
    if (Shot.Delay <= 0.f)
    {
      LaunchAtMark({Shot.Actor, Shot.LocalOffset}, Shot.From, Shot.bFinisher, .6f);
    }
  }
  Volley.RemoveAll([](const FVolleyShot& Shot) { return Shot.Delay <= 0.f; });
}

void AIsdkSamplePawnClass::LaunchSnap(const FTransform& Shot, bool bLeft, float PinDistance)
{
  const double Now = GetWorld()->GetTimeSeconds();
  if (RecentSnap.IsValid() && bLeft != bPendingLeft && Now <= PendingUntil &&
      RecentSnap->JoinSnap(Shot.GetLocation()))
  {
    RecentSnap.Reset();
    return;
  }
  if (auto* Spark = GetWorld()->SpawnActorDeferred<ASnapFireball>(
      ASnapFireball::StaticClass(), Shot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
  {
    Spark->EnableSnapArc();
    if (PinDistance>0.f) Spark->ExtendToPin(PinDistance);
    Spark->FinishSpawning(Shot);
    RecentSnap = Spark;
    PendingUntil = Now + .15;
    bPendingLeft = bLeft;
  }
}

void AIsdkSamplePawnClass::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  LastDeltaSeconds = DeltaSeconds;
  if (!IsLocallyControlled())
  {
    RecentSnap.Reset();
    Punches[0] = Punches[1] = {};
    UpdateHitZones(nullptr);
    Barrage->Clear();
    Barrage->UpdateMarks(GetPawnViewLocation(), DeltaSeconds);
    Volley.Reset();
    FistWalks[0] = FistWalks[1] = {};
    PullHands[0] = PullHands[1] = {};
    for (auto& Ring : GripRings) Ring->SetVisibility(false);
    bWalking = false;
    bPalmsTogether = false;
    EndCast();
    for (FTrackedSnapHand& Hand : TrackedSnapHands)
    {
      *Hand.Gesture = {};
    }
    for (FInventoryHand& Hand : InventoryHands)
    {
      Hand.bTracked = false;
    }
    UpdateInventory(DeltaSeconds);
    return;
  }

  for (FInventoryHand& Hand : InventoryHands)
  {
    Hand.bTracked = false;
    Hand.SnapBlock = FMath::Max(0.f, Hand.SnapBlock - DeltaSeconds);
  }

  FCastHand CastInput[2];
  UCameraComponent* ViewCamera = FindComponentByClass<UCameraComponent>();
  UpdateTraining(ViewCamera, DeltaSeconds);
  TOptional<FVector> LeftWrist, RightWrist;
  const bool bGrabPull = CVarGrabPull.GetValueOnGameThread() != 0;
  const int32 MoveMask = CVarMoveHand.GetValueOnGameThread();
  for (int32 I=0; I<2; ++I)
  {
    // Clear the previous grip before snap arbitration on a live mode change.
    if (!AllowsFistMovement(MoveMask,I))
    {
      PullHands[I] = {};
      FistWalks[I] = {};
    }
  }
  FVector RawWrist[2] = {FVector::ZeroVector,FVector::ZeroVector};
  float Curls[2] = {2.f, 2.f};
  float Thumbs[2] = {0.f, 0.f};
  bool bPointed[2] = {false, false};
  FVector Tips[2][2] = {{FVector::ZeroVector, FVector::ZeroVector}, {FVector::ZeroVector, FVector::ZeroVector}};
  for (FTrackedSnapHand& Hand : TrackedSnapHands)
  {
    UIsdkHandMeshComponent* Mesh = Hand.Mesh.Get();
    UObject* Source = Mesh ? Mesh->GetJointsDataSource().GetObject() : nullptr;
    if (!IsValid(Source) || !Source->Implements<UIsdkIRootPose>() ||
        !IIsdkIHandJoints::Execute_IsHandJointDataValid(Source) ||
        !IIsdkIRootPose::Execute_IsRootPoseValid(Source))
    {
      Hand.Gesture->Missing(DeltaSeconds);
      continue;
    }

    const UIsdkConditional* Confidence = IIsdkIRootPose::Execute_GetRootPoseHighConfidenceConditional(Source);
    const UIsdkHandData* Data = IIsdkIHandJoints::Execute_GetHandData(Source);
    if (!Confidence || !Confidence->GetResolvedValue() || !IsValid(Data) ||
        !Data->GetJointPoses().IsValidIndex(static_cast<uint8>(EIsdkHandBones::HandPinkyTip)))
    {
      Hand.Gesture->Missing(DeltaSeconds);
      continue;
    }

    const auto Joint = [Data](EIsdkHandBones Bone)
    {
      return Data->GetJointPose(static_cast<uint8>(Bone)).GetLocation();
    };
    const FVector Wrist = Joint(EIsdkHandBones::HandWristRoot);
    const FVector Knuckle = Joint(EIsdkHandBones::HandMiddle1);
    const double HandLength = FVector::Distance(Wrist, Knuckle);
    if (!FMath::IsFinite(HandLength) || HandLength < UE_KINDA_SMALL_NUMBER)
    {
      Hand.Gesture->Missing(DeltaSeconds);
      continue;
    }

    const FVector MiddleTip = Joint(EIsdkHandBones::HandMiddleTip);
    const FVector ThumbTip = Joint(EIsdkHandBones::HandThumbTip);
    const FVector MiddleDistal = Joint(EIsdkHandBones::HandMiddle3);
    const FVector Palm = Joint(EIsdkHandBones::HandPalm);
    if (MiddleTip.ContainsNaN() || MiddleDistal.ContainsNaN() || ThumbTip.ContainsNaN() || Palm.ContainsNaN())
    {
      Hand.Gesture->Missing(DeltaSeconds);
      continue;
    }

    FTransform Root = IIsdkIRootPose::Execute_GetRootPose(Source);
    const FVector UnconstrainedWrist = Root.TransformPosition(Wrist);
    if (ViewCamera)
    {
      const FVector Eye = ViewCamera->GetComponentLocation();
      FCollisionQueryParams Query(SCENE_QUERY_STAT(HandCover), false, this);
      for (const auto Bone : {EIsdkHandBones::HandWristRoot, EIsdkHandBones::HandPalm,
          EIsdkHandBones::HandIndex1, EIsdkHandBones::HandMiddle1, EIsdkHandBones::HandPinky1,
          EIsdkHandBones::HandThumbTip, EIsdkHandBones::HandIndexTip, EIsdkHandBones::HandMiddleTip,
          EIsdkHandBones::HandRingTip, EIsdkHandBones::HandPinkyTip})
      {
        const FVector Point = Root.TransformPosition(Joint(Bone));
        const float Radius = Bone == EIsdkHandBones::HandPalm ? 3.8f : 1.6f;
        Root.AddToTranslation(HandCover::Correction(*GetWorld(), Query, Eye, Point, Radius));
      }
      Mesh->SetWorldLocation(Root.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
    }
    const bool bLeft = IIsdkIHandJoints::Execute_GetHandedness(Source) == EIsdkHandedness::Left;
    (bLeft ? LeftWrist : RightWrist) = Root.TransformPosition(Wrist);
    RawWrist[bLeft ? 0 : 1] = UnconstrainedWrist;
    Tips[bLeft ? 0 : 1][0] = Root.TransformPosition(Joint(EIsdkHandBones::HandIndexTip));
    Tips[bLeft ? 0 : 1][1] = Root.TransformPosition(MiddleTip);
    const FVector ContactPoint = FMath::ClosestPointOnSegment(ThumbTip, MiddleDistal, MiddleTip);
    const float PinchGap = FVector::Distance(ThumbTip, ContactPoint) / HandLength;
    const float PalmDistance = FVector::Distance(MiddleTip, Palm) / HandLength;
    bool bBlockSnap = false;
    {
      FInventoryHand& Inv = InventoryHands[bLeft ? 0 : 1];
      const FVector IndexTipWorld = Root.TransformPosition(Joint(EIsdkHandBones::HandIndexTip));
      const FVector ThumbTipWorld = Root.TransformPosition(ThumbTip);
      const FVector WristWorld = Root.TransformPosition(Wrist);
      const FVector Forward = (Root.TransformPosition(Knuckle) - WristWorld).GetSafeNormal();
      const FVector Across = (Root.TransformPosition(Joint(EIsdkHandBones::HandIndex1)) -
                              Root.TransformPosition(Joint(EIsdkHandBones::HandPinky1))).GetSafeNormal();
      // Index knuckle sits on the thumb side, so the cross product points out of the
      // back of the left hand and out of the palm of the right hand.
      const FVector Normal = FVector::CrossProduct(Forward, Across).GetSafeNormal() * (bLeft ? -1.0 : 1.0);
      if (!Forward.IsNearlyZero() && !Across.IsNearlyZero() && !Normal.IsNearlyZero() &&
          !IndexTipWorld.ContainsNaN() && !ThumbTipWorld.ContainsNaN())
      {
        Inv.bTracked = true;
        Inv.Wrist = WristWorld;
        Inv.Palm = Root.TransformPosition(Palm);
        Inv.PalmNormal = Normal;
        Inv.Pinch = (IndexTipWorld + ThumbTipWorld) * 0.5;
        Inv.PinchGap = FVector::Distance(IndexTipWorld, ThumbTipWorld);
        Inv.Frame = FRotationMatrix::MakeFromXY(Forward, Across).ToQuat();
      }
      // A thumb/index pinch in empty space can accompany a thumb/middle snap.
      const bool bSelecting = !bLeft && bPouchOpen && Pouch && Pouch->GetHighlightedSlot() != INDEX_NONE
          && (Inv.bPinching || Inv.PinchGap <= 2.f);
      bBlockSnap = Inv.SnapBlock > 0.f || IsHolding(bLeft ? 0 : 1) || bSelecting ||
                   (!bLeft && bUnequipPending) || (bLeft && Inv.bPinching);
    }
    {
      // All four fingers must open before the wrist pouch does.
      float& Curl = Curls[bLeft ? 0 : 1];
      Curl = PalmDistance;
      for (EIsdkHandBones Finger : {EIsdkHandBones::HandIndexTip, EIsdkHandBones::HandRingTip,
                                   EIsdkHandBones::HandPinkyTip})
      {
        Curl = FMath::Max(Curl, float(FVector::Distance(Joint(Finger), Palm) / HandLength));
      }
      const FVector ThumbWay = Root.TransformVector(ThumbTip - Joint(EIsdkHandBones::HandThumb2)).GetSafeNormal();
      Thumbs[bLeft ? 0 : 1] = ThumbWay.Z > .4
          ? float(FVector::Distance(ThumbTip, Joint(EIsdkHandBones::HandIndex1)) / HandLength) : 0.f;
    }
    {
      const int32 Index = bLeft ? 0 : 1;
      const auto Reach = [&](EIsdkHandBones Tip) { return FVector::Distance(Joint(Tip), Palm) / HandLength; };
      const bool bFree = InventoryHands[Index].bTracked && !IsHolding(Index) && !InventoryHands[Index].bPinching &&
          !bPalmsTogether && !bWallReady && Health > 0.f && !bPouchOpen;
      const FVector4 Fingers(Reach(EIsdkHandBones::HandIndexTip), PalmDistance,
          Reach(EIsdkHandBones::HandRingTip), Reach(EIsdkHandBones::HandPinkyTip));
      CastInput[Index] = {InventoryHands[Index].bTracked,Root.TransformPosition(Palm),
          Tips[Index][0],Tips[Index][1],Root.TransformPosition(Knuckle),ReadPose(Fingers,Signs[Index].Pose)};
      if (CastInput[Index].Tracked && CastInput[Index].Pose!=ECastPose::Point)
        bWaitPointRelease[Index]=false;
      Barrage->UpdateHand(Index, bFree && !bWaitPointRelease[Index], Fingers,
          Root.TransformPosition(Joint(EIsdkHandBones::HandIndex1)), Tips[Index][0], DeltaSeconds);
      bPointed[Index] = true;
      if (Barrage->IsPointing(Index))
      {
        *Hand.Gesture = {};
        FistWalks[Index] = {};
        continue;
      }
    }
    // Closing the walking fist must not count as a snap.
    const int32 MoveIndex = bLeft ? 0 : 1;
    // Both hands contribute to the recipe until contact or cancellation.
    const bool bCasting = bWallReady;
    if (HasResult() || bCasting || bBlockSnap || (bGrabPull ? PullHands[MoveIndex].IsGripping() : FistWalks[MoveIndex].IsWalking()))
    {
      *Hand.Gesture = {};
      continue;
    }
    if (Hand.Gesture->Update(DeltaSeconds, PinchGap, PalmDistance))
    {
      TrySnap(Root.TransformPosition(MiddleTip), bLeft);
      // Fingers can fold into a fist after a snap. Ask for an open hand again.
      FistWalks[bLeft ? 0 : 1] = {};
      PullHands[MoveIndex] = {};
    }
  }
  for (int32 Index = 0; Index < 2; ++Index)
  {
    if (!bPointed[Index])
    {
      Barrage->UpdateHand(Index, false, FVector4(0, 0, 0, 0), FVector::ZeroVector, FVector::ZeroVector, DeltaSeconds);
    }
    Gloves->UpdateHand(Index, InventoryHands[Index].bTracked, InventoryHands[Index].Palm, Tips[Index][0], Tips[Index][1],
        DeltaSeconds);
  }
  if (ViewCamera)
  {
    Gloves->UpdatePuffs(DeltaSeconds, ViewCamera->GetComponentLocation());
  }
  if (HasResult())
  {
    UpdateRestart(CastInput,DeltaSeconds);
    return;
  }
  ProcessCasting(CastInput,DeltaSeconds);
  const FVector BeforeMove = GetActorLocation();
  // One straight finger counts as an open hand here, but pointing must not open the pouch.
  LastLeftCurl = !bPouchOpen && Barrage->IsPosed(0) ? 0.f : Curls[0];
  if (bGrabPull)
  {
    FistWalks[0] = FistWalks[1] = {};
    FVector Steps[2];
    const FVector Eye = ViewCamera ? ViewCamera->GetComponentLocation() : GetPawnViewLocation();
    const FRotator Facing(0,ViewCamera ? ViewCamera->GetComponentRotation().Yaw : 0.f,0);
    for (int32 I=0; I<2; ++I)
    {
      const auto& Hand = InventoryHands[I];
      const bool bFree = AllowsFistMovement(MoveMask,I) && ViewCamera && Hand.bTracked && Health > 0.f && !bPalmsTogether && !bWallReady &&
          !bPouchOpen && !IsHolding(I) && !Barrage->IsPointing(I);
      Steps[I] = PullHands[I].Update(DeltaSeconds,bFree,Curls[I],RawWrist[I]-BeforeMove,
          Facing.UnrotateVector(RawWrist[I]-Eye));
      if (GripRings.IsValidIndex(I))
      {
        auto* Ring = GripRings[I].Get();
        Ring->SetVisibility(PullHands[I].IsGripping());
        if (Ring->IsVisible())
        {
          const FVector TowardEye = (Eye-Hand.Palm).GetSafeNormal();
          Ring->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(TowardEye).ToQuat(),
              Hand.Palm-TowardEye*2.,FVector(.17)));
        }
      }
    }
    bWalking = PullHands[0].IsGripping() || PullHands[1].IsGripping();
    const FVector Step = FGrabPull::Combine(Steps[0],Steps[1]);
    if (!Step.IsNearlyZero()) Walk(Step.GetSafeNormal(),Step.Size()/DeltaSeconds,DeltaSeconds);
  }
  else
  {
    PullHands[0] = PullHands[1] = {};
    for (auto& Ring : GripRings) Ring->SetVisibility(false);
    UpdateFistWalk(false, LeftWrist.IsSet(), LeftWrist.Get(FVector::ZeroVector), Curls[0], Thumbs[0], DeltaSeconds);
    UpdateFistWalk(true, RightWrist.IsSet(), RightWrist.Get(FVector::ZeroVector) + GetActorLocation() - BeforeMove,
        Curls[1], Thumbs[1], DeltaSeconds);
  }
  const FVector Movement = GetActorLocation() - BeforeMove;
  for (FInventoryHand& Hand : InventoryHands)
  {
    Hand.Wrist += Movement;
    Hand.Palm += Movement;
    Hand.Pinch += Movement;
  }
  UpdateInventory(DeltaSeconds);
  UpdateBarrage(DeltaSeconds);
  if (LeftWrist.IsSet())
  {
    LeftWrist.GetValue() += Movement;
  }
  if (RightWrist.IsSet())
  {
    RightWrist.GetValue() += Movement;
  }
  if (ViewCamera)
  {
    if (!Body)
    {
      Body = NewObject<UVRMannequin>(this, TEXT("VRBody"));
      Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Body->SetOnlyOwnerSee(true);
      Body->SetCastShadow(false);
      Body->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr,
          TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
      Body->RegisterComponent();
    }
    if (Body->GetSkinnedAsset())
    {
      Body->UpdateBody(ViewCamera->GetComponentTransform(), LeftWrist, RightWrist, DeltaSeconds);
    }
  }
  UpdateHitZones(ViewCamera);
  UpdateDebugHeight();
}

void AIsdkSamplePawnClass::UpdateDebugHeight()
{
#if !UE_BUILD_SHIPPING
  if (HeightLabel && HeightLabelTime > 0.f)
  {
    HeightLabelTime -= LastDeltaSeconds;
    if (HeightLabelTime <= 0.f)
    {
      HeightLabel->SetVisibility(false);
    }
  }
  const APlayerController* Player = Cast<APlayerController>(GetController());
  if (!Player)
  {
    return;
  }
  const bool bUp = Player->IsInputKeyDown(EKeys::PageUp) || Player->WasInputKeyJustPressed(EKeys::PageUp);
  const bool bDown = Player->IsInputKeyDown(EKeys::PageDown) || Player->WasInputKeyJustPressed(EKeys::PageDown);
  if (Player->WasInputKeyJustPressed(EKeys::Home))
  {
    VRHeightOffset(0.f);
    return;
  }
  if (bUp == bDown || Player->IsInputKeyDown(EKeys::Home))
  {
    NextHeightRepeat = .4f;
    return;
  }
  const FKey Key = bUp ? EKeys::PageUp : EKeys::PageDown;
  const bool bPressed = Player->WasInputKeyJustPressed(Key);
  const float Held = Player->GetInputKeyTimeDown(Key);
  if (bPressed || Held >= NextHeightRepeat)
  {
    NextHeightRepeat = bPressed ? .4f : Held + .15f;
    const bool bFine = Player->IsInputKeyDown(EKeys::LeftShift) || Player->IsInputKeyDown(EKeys::RightShift);
    VRHeightOffset(DebugHeightOffset + (bUp ? 1.f : -1.f) * (bFine ? 1.f : 5.f));
  }
#endif
}

void AIsdkSamplePawnClass::VRHeightOffset(float Centimeters)
{
#if !UE_BUILD_SHIPPING
  if (!FMath::IsFinite(Centimeters) || !GetRootComponent())
  {
    return;
  }
  const float Target = FMath::Clamp(Centimeters, -60.f, 60.f);
  const float Delta = Target - DebugHeightOffset;
  DebugHeightOffset = Target;
  AddActorWorldOffset(FVector(0, 0, Delta));
  if (Body)
  {
    Body->ShiftStandingHeight(Delta);
  }
  const FString Message = FString::Printf(TEXT("Height offset  %+.1f cm"), DebugHeightOffset);
  UE_LOG(LogTemp, Log, TEXT("%s"), *Message);
  if (!HeightLabel)
  {
    if (auto* Camera = FindComponentByClass<UCameraComponent>())
    {
      HeightLabel = NewObject<UTextRenderComponent>(this, TEXT("DebugHeightLabel"));
      HeightLabel->SetupAttachment(Camera);
      HeightLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      HeightLabel->SetOnlyOwnerSee(true);
      HeightLabel->SetHorizontalAlignment(EHTA_Center);
      HeightLabel->SetTextRenderColor(FColor::Cyan);
      HeightLabel->SetWorldSize(3.f);
      const FVector Offset(110,0,-20);
      HeightLabel->SetRelativeLocationAndRotation(Offset, (-Offset).Rotation());
      HeightLabel->RegisterComponent();
    }
  }
  if (HeightLabel)
  {
    HeightLabel->SetText(FText::FromString(Message));
    HeightLabel->SetVisibility(true);
    HeightLabelTime = 2.f;
  }
#endif
}

void AIsdkSamplePawnClass::UpdateFistWalk(bool bRightHand, bool bTracked, FVector WristWorld,
    float CurlDistance, float ThumbUp, float DeltaSeconds)
{
  const UCameraComponent* View = FindComponentByClass<UCameraComponent>();
  const int32 Index = bRightHand ? 1 : 0;
  FFistWalk& Fist = FistWalks[Index];
  const bool bOtherWalks = FistWalks[1 - Index].IsWalking();
  // Clapping, holding an item or using the pouch also closes the hands.
  if (!AllowsFistMovement(CVarMoveHand.GetValueOnGameThread(),Index) ||
      !View || !IsLocallyControlled() || bPalmsTogether || bWallReady || bPouchOpen || IsHolding(Index) || bOtherWalks ||
      Barrage->IsPointing(Index))
  {
    Fist = {};
  }
  else
  {
    const FRotator Facing(0, View->GetComponentRotation().Yaw, 0);
    Fist.Update(DeltaSeconds, bTracked, CurlDistance, ThumbUp,
        Facing.UnrotateVector(WristWorld - View->GetComponentLocation()), Facing.Yaw, bRightHand);
  }
  bWalking = Fist.IsWalking() || bOtherWalks;
  if (Fist.IsWalking())
  {
    Walk(Fist.GetDirection(), Fist.GetSpeed(), DeltaSeconds);
  }
}

void AIsdkSamplePawnClass::Walk(const FVector& Direction, float Speed, float DeltaSeconds)
{
  FVector Step = Direction * Speed * FMath::Min(DeltaSeconds, 0.05f);
  const UCameraComponent* Camera = FindComponentByClass<UCameraComponent>();
  const FVector Eye = Camera ? Camera->GetComponentLocation() : GetPawnViewLocation();
  FCollisionQueryParams Query(SCENE_QUERY_STAT(FistWalk), false, this);
  // Step over small things on the floor.
  for (TActorIterator<AInventoryItemActor> It(GetWorld()); It; ++It)
  {
    Query.AddIgnoredActor(*It);
  }
  FCollisionQueryParams GroundQuery = Query;
  FHitResult Floor;
  while (GetWorld()->LineTraceSingleByChannel(Floor, Eye, Eye - FVector::UpVector * 300, ECC_Visibility, GroundQuery)
         && (Cast<AWallSpike>(Floor.GetActor()) || Cast<AStonePrison>(Floor.GetActor()) ||
             (Floor.bStartPenetrating && Cast<AAlchemyWall>(Floor.GetActor()))))
  {
    GroundQuery.AddIgnoredActor(Floor.GetActor());
  }
  if (!Floor.bBlockingHit)
  {
    return;
  }
  const double HalfHeight = FMath::Max(19.0, (Eye.Z - Floor.ImpactPoint.Z) * 0.5);
  const FVector Center = Floor.ImpactPoint + FVector::UpVector * (HalfHeight + 3);
  FHitResult Obstacle;
  if (AAlchemyWall::SweepWalk(*GetWorld(), Center, Center + Step, HalfHeight, Query, Obstacle))
  {
    Step *= Obstacle.Time;
  }
  const FVector Next = Floor.ImpactPoint + Step;
  FHitResult Ground;
  if (GetWorld()->LineTraceSingleByChannel(Ground, Next + FVector::UpVector * 10,
      Next - FVector::UpVector * 10, ECC_Visibility, GroundQuery) && Ground.ImpactNormal.Z > 0.7)
  {
    Step.Z = Ground.ImpactPoint.Z - Floor.ImpactPoint.Z;
    AddActorWorldOffset(Step);
  }
}

void AIsdkSamplePawnClass::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
  UIsdkConsoleParser::UnregisterListener(this);
  for (auto& Sentry : Sentries)
  {
    if (IsValid(Sentry)) Sentry->Destroy();
  }
  Super::EndPlay(EndPlayReason);
}

void AIsdkSamplePawnClass::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
  Super::SetupPlayerInputComponent(PlayerInputComponent);
}

bool AIsdkSamplePawnClass::ProcessConsoleCommand(const TArray<FString>& TextArgs, UWorld* World)
{
  if (TextArgs.Num() > 0 && TextArgs[0].ToLower() == TEXT("soundoff"))
  {
    UE_LOG(LogTemp, Log, TEXT("%s"), *GetName());
    return true;
  }
  return false;
}

namespace
{
constexpr float PinchStartGap = 2.0f;   // cm between index and thumb tips.
constexpr float PinchEndGap = 4.0f;
constexpr float PouchReach = 3.2f;      // Pinch distance to a pouch miniature.
constexpr float QuickReach = 10.0f;     // Pinch distance to a hip slot.
constexpr float WorldReach = 3.0f;      // Pinch distance to an item's bounds.
constexpr float WristStoreReach = 15.0f;
constexpr float PouchOpenDot = 0.70f;
constexpr float PouchCloseDot = 0.45f;
constexpr float PouchOpenDelay = 0.20f;
constexpr int32 SulfurStock = 6;
constexpr float SulfurRefillTime = 8.f;  // Seconds per new lump while below the stock.
}

bool AIsdkSamplePawnClass::IsHolding(int32 HandIndex) const
{
  return InventoryHands[HandIndex].Held.IsValid();
}

bool AIsdkSamplePawnClass::IsInventoryBusy() const
{
  return bPouchOpen || IsHolding(0) || IsHolding(1);
}

void AIsdkSamplePawnClass::HoldItem(int32 HandIndex, AInventoryItemActor* Item, bool bSnapToHand)
{
  FInventoryHand& Hand = InventoryHands[HandIndex];
  Item->SetHeld(true);
  const FTransform HandFrame(Hand.Frame, Hand.Pinch);
  if (bSnapToHand)
  {
    Item->SetActorLocationAndRotation(Hand.Pinch, Hand.Frame);
  }
  // Keep the item's scale out of the offset so following the hand never resizes it.
  FTransform Relative = Item->GetActorTransform().GetRelativeTransform(HandFrame);
  Relative.SetScale3D(FVector::OneVector);
  Hand.HeldOffset = Relative;
  Hand.Held = Item;
}

void AIsdkSamplePawnClass::StartPinch(int32 HandIndex)
{
  FInventoryHand& Hand = InventoryHands[HandIndex];
  if (IsHolding(HandIndex) || !Inventory || !Pouch)
  {
    return;
  }

  struct FPick
  {
    EInventoryPocket Pocket = EInventoryPocket::Pouch;
    int32 Index = INDEX_NONE;
    double Distance = TNumericLimits<double>::Max();
  } Pick;
  const auto Consider = [&](EInventoryPocket Pocket, float Reach)
  {
    const TArray<FInventorySlot>& Slots = Inventory->GetSlots(Pocket);
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
      const double Distance = FVector::Distance(Hand.Pinch, Pouch->GetSlotLocation(Pocket, Index));
      if (!Slots[Index].IsEmpty() && Distance <= Reach && Distance < Pick.Distance)
      {
        Pick = {Pocket, Index, Distance};
      }
    }
  };
  // Pinching the worn circle and pulling it away takes it off.
  if (HandIndex == 1 && Inventory->GetActiveCircle() && InventoryHands[0].bTracked &&
      FVector::Distance(Hand.Pinch, GetHandBack(4.5f)) <= 4.f)
  {
    bUnequipPending = true;
    return;
  }
  // Only the right hand reaches into the pouch; the left one is holding it open.
  if (bPouchOpen && HandIndex == 1)
  {
    Pick.Index = Pouch->GetHighlightedSlot();
    if (Pick.Index == INDEX_NONE)
    {
      return; // A missed pinch in the pouch must not grab something behind it.
    }
  }
  if (Pick.Index == INDEX_NONE && QuickSlotLocations.Num() > 0)
  {
    Consider(EInventoryPocket::Quick, QuickReach);
  }
  if (Pick.Index != INDEX_NONE)
  {
    UInventoryItemDefinition* Item = Inventory->TakeOne(Pick.Pocket, Pick.Index);
    if (AInventoryItemActor* Spawned = AInventoryItemActor::SpawnFor(*GetWorld(), Item, FTransform(Hand.Frame, Hand.Pinch), this))
    {
      HoldItem(HandIndex, Spawned, true);
      Hand.SourceSlot = Pick.Index;
      Hand.bFromQuickSlot = Pick.Pocket == EInventoryPocket::Quick;
    }
    else if (Item)
    {
      Inventory->TryAddToSlot(Pick.Pocket, Pick.Index, Item);
    }
    return;
  }

  AInventoryItemActor* Nearest = nullptr;
  double NearestDistance = WorldReach * WorldReach;
  for (TActorIterator<AInventoryItemActor> It(GetWorld()); It; ++It)
  {
    AInventoryItemActor* Candidate = *It;
    if (Candidate->IsHeld() || Candidate->IsStoring() || !Candidate->GetItem())
    {
      continue;
    }
    const double Distance = Candidate->GetComponentsBoundingBox().ComputeSquaredDistanceToPoint(Hand.Pinch);
    if (Distance <= NearestDistance)
    {
      Nearest = Candidate;
      NearestDistance = Distance;
    }
  }
  if (Nearest)
  {
    HoldItem(HandIndex, Nearest, false);
  }
}

void AIsdkSamplePawnClass::EndPinch(int32 HandIndex)
{
  FInventoryHand& Hand = InventoryHands[HandIndex];
  AInventoryItemActor* Item = Hand.Held.Get();
  const int32 SourceSlot = Hand.SourceSlot;
  Hand.SourceSlot = INDEX_NONE;
  Hand.Held = nullptr;
  if (Item || (HandIndex == 1 && bUnequipPending))
  {
    Hand.SnapBlock = 0.3f;
  }
  if (HandIndex == 1)
  {
    bUnequipPending = false;
  }
  if (!Item || !Inventory)
  {
    return;
  }
  // A fast release throws. Hands often leave the cameras mid-throw, so losing one counts
  // too, but only at a speed that cannot be a tracking hiccup.
  const FVector Toss = Hand.Throw.Release();
  if (Item->GetItem() && Item->GetItem()->ItemType == EInventoryItemType::Ingredient &&
      Toss.Size() >= FThrowTracker::MinSpeed * (Hand.bTracked ? 1. : 1.8))
  {
    Item->Throw(Toss);
    return;
  }
  // Wearing a circle wins over storing it, since the back of the hand sits next to the wrist.
  UInventoryItemDefinition* Definition = Item->GetItem();
  const EInventoryPocket Source = Hand.bFromQuickSlot ? EInventoryPocket::Quick : EInventoryPocket::Pouch;
  if (!Hand.bTracked && SourceSlot != INDEX_NONE &&
      (Inventory->TryAddToSlot(Source, SourceSlot, Definition) == 0 || Inventory->TryAdd(Definition) == 0))
  {
    Item->Destroy();
    return;
  }
  const bool bReleasedOnSlot = SourceSlot != INDEX_NONE && Source == EInventoryPocket::Pouch &&
      bPouchOpen && FVector::Distance(Hand.Pinch, Pouch->GetSlotLocation(Source, SourceSlot)) <= PouchReach;
  if (HandIndex == 1 && Hand.bTracked && InventoryHands[0].bTracked && Definition &&
      Definition->ItemType == EInventoryItemType::Circle &&
      (bReleasedOnSlot || FVector::Distance(Hand.Pinch, GetHandBack(4.5f)) <= 6.f))
  {
    const FVector Back = GetHandBack(2.8f);
    Item->StoreAway(Back);
    if (UInventoryItemDefinition* Previous = Inventory->EquipCircle(Definition))
    {
      const bool bReturned = SourceSlot != INDEX_NONE && Inventory->TryAddToSlot(Source, SourceSlot, Previous) == 0;
      if (!bReturned && Inventory->TryAdd(Previous) != 0)
      {
        AInventoryItemActor::SpawnFor(*GetWorld(), Previous, FTransform(Back + FVector::UpVector * 10.f), this);
      }
    }
    if (CircleEquipSound)
    {
      UGameplayStatics::PlaySoundAtLocation(this, CircleEquipSound, Back);
    }
    return;
  }
  const auto Store = [this, Item](const FVector& Target)
  {
    Item->StoreAway(Target);
    if (PouchStoreSound)
    {
      UGameplayStatics::PlaySoundAtLocation(this, PouchStoreSound, Target);
    }
  };

  if (Pouch && Hand.bTracked)
  {
    int32 Nearest = INDEX_NONE;
    double NearestDistance = QuickReach;
    for (int32 Index = 0; Index < QuickSlotLocations.Num(); ++Index)
    {
      const double Distance = FVector::Distance(Hand.Pinch, QuickSlotLocations[Index]);
      if (Distance <= NearestDistance)
      {
        Nearest = Index;
        NearestDistance = Distance;
      }
    }
    if (Nearest != INDEX_NONE && Inventory->TryAddToSlot(EInventoryPocket::Quick, Nearest, Item->GetItem()) == 0)
    {
      Store(QuickSlotLocations[Nearest]);
      return;
    }
  }
  const FInventoryHand& Left = InventoryHands[0];
  if (HandIndex == 1 && Hand.bTracked && Left.bTracked &&
      FVector::Distance(Hand.Pinch, Left.Wrist) <= WristStoreReach &&
      Inventory->TryAdd(Item->GetItem()) == 0)
  {
    Store(Left.Palm);
    return;
  }
  // Pouch full, too far away or tracking lost: the item simply falls.
  Item->SetHeld(false);
}

void AIsdkSamplePawnClass::UpdateInventory(float DeltaSeconds)
{
  if (!Pouch || !Inventory)
  {
    return;
  }
  const UCameraComponent* Camera = FindComponentByClass<UCameraComponent>();
  const FVector Eye = Camera ? Camera->GetComponentLocation() : GetPawnViewLocation();

  // Hip slots follow the body's heading, not the head, so looking down does not move them.
  {
    const float Heading = Body ? Body->GetHeading() : (Camera ? Camera->GetComponentRotation().Yaw : GetViewRotation().Yaw);
    const float Height = Body ? Body->GetStandingHeight() : 168.f;
    const FVector Forward = FRotator(0, Heading, 0).Vector();
    const FVector Right = FRotator(0, Heading + 90, 0).Vector();
    const FVector Hip = Eye - FVector::UpVector * (0.42f * Height) + Forward * 5.f;
    QuickSlotLocations = {Hip - Right * 18.f, Hip + Right * 18.f};
    TArray<bool> Reveal;
    for (const FVector& Slot : QuickSlotLocations)
    {
      bool bNear = false;
      for (const FInventoryHand& Hand : InventoryHands)
      {
        bNear |= Hand.bTracked && FVector::Distance(Hand.Pinch, Slot) <= 20.f;
      }
      Reveal.Add(bNear);
    }
    Pouch->PlaceQuickSlots(QuickSlotLocations, Eye, Reveal);
  }

  const FInventoryHand& Left = InventoryHands[0];
  const double Facing = Left.bTracked ? FVector::DotProduct(Left.PalmNormal, (Eye - Left.Palm).GetSafeNormal()) : -1.0;
  if (!bPouchOpen)
  {
    const bool bWant = Left.bTracked && !bWallReady && !bWalking && !IsHolding(0) && LastLeftCurl >= 0.86f && Facing >= PouchOpenDot;
    PouchDwell = bWant ? PouchDwell + DeltaSeconds : 0.f;
    if (PouchDwell >= PouchOpenDelay)
    {
      bPouchOpen = true;
      if (PouchOpenSound)
      {
        UGameplayStatics::PlaySoundAtLocation(this, PouchOpenSound, Left.Palm);
      }
    }
  }
  else if (!Left.bTracked || bWalking || IsHolding(0) || LastLeftCurl < 0.68f || Facing < PouchCloseDot)
  {
    bPouchOpen = false;
    PouchDwell = 0.f;
  }
  if (bPouchOpen)
  {
    Pouch->ShowPouch(Left.Palm, Left.PalmNormal, Eye);
    const FInventoryHand& Right = InventoryHands[1];
    Pouch->HighlightNearest(Right.Pinch, Eye, Right.bTracked && !IsHolding(1) ? PouchReach : 0.f);
  }
  else if (Pouch->IsPouchShown())
  {
    Pouch->HidePouch();
  }

  for (int32 HandIndex = 0; HandIndex < 2; ++HandIndex)
  {
    FInventoryHand& Hand = InventoryHands[HandIndex];
    if (!Hand.bTracked)
    {
      if (Hand.bPinching || IsHolding(HandIndex))
      {
        Hand.bPinching = false;
        EndPinch(HandIndex);
      }
      Hand.Throw = {};
      continue;
    }
    Hand.Throw.Add(Hand.Pinch - GetActorLocation(), DeltaSeconds);
    if (!bWallReady && !Hand.bPinching && Hand.PinchGap <= PinchStartGap)
    {
      Hand.bPinching = true;
      StartPinch(HandIndex);
    }
    else if (Hand.bPinching && Hand.PinchGap >= PinchEndGap)
    {
      Hand.bPinching = false;
      EndPinch(HandIndex);
    }
    if (HandIndex == 1 && bUnequipPending && Hand.bPinching && !IsHolding(1) &&
        FVector::Distance(Hand.Pinch, GetHandBack(4.5f)) >= 10.f)
    {
      bUnequipPending = false;
      UInventoryItemDefinition* Worn = Inventory->UnequipCircle();
      if (AInventoryItemActor* Spawned = AInventoryItemActor::SpawnFor(*GetWorld(), Worn, FTransform(Hand.Frame, Hand.Pinch), this))
      {
        HoldItem(1, Spawned, true);
      }
      else if (Worn)
      {
        Inventory->EquipCircle(Worn);
      }
    }
    if (AInventoryItemActor* Item = Hand.Held.Get())
    {
      FTransform Target = Hand.HeldOffset * FTransform(Hand.Frame, Hand.Pinch);
      Item->SetActorLocationAndRotation(Target.GetLocation(), Target.GetRotation());
    }
  }

  RefillSulfur(DeltaSeconds);
  UpdateCircleMark();
  ClapQuiet = IsInventoryBusy() ? 0.5f : FMath::Max(0.f, ClapQuiet - DeltaSeconds);
}

void AIsdkSamplePawnClass::LoadStarterInventory()
{
  Sulfur = LoadObject<UInventoryItemDefinition>(nullptr, TEXT("/Game/Inventory/DA_Sulfur.DA_Sulfur"));
  if (Sulfur && Inventory->CountOf(Sulfur)<SulfurStock)
    Inventory->TryAdd(Sulfur,SulfurStock-Inventory->CountOf(Sulfur));
  SulfurWait = SulfurRefillTime;
}

void AIsdkSamplePawnClass::RefillSulfur(float DeltaSeconds)
{
  if (!Sulfur || Inventory->CountOf(Sulfur) >= SulfurStock)
  {
    SulfurWait = SulfurRefillTime;
  }
  else if ((SulfurWait -= DeltaSeconds) <= 0.f)
  {
    SulfurWait = SulfurRefillTime;
    Inventory->TryAdd(Sulfur);
  }
}

FVector AIsdkSamplePawnClass::GetHandBack(float Lift) const
{
  const FInventoryHand& Left = InventoryHands[0];
  return Left.Palm - Left.PalmNormal * Lift;
}

void AIsdkSamplePawnClass::UpdateCircleMark()
{
  if (!CircleMark || !Inventory)
  {
    return;
  }
  UInventoryItemDefinition* Circle = Inventory->GetActiveCircle();
  const FInventoryHand& Left = InventoryHands[0];
  if (!Circle || !Left.bTracked)
  {
    CircleMark->SetVisibility(false);
    return;
  }
  if (CircleMarkItem != Circle)
  {
    CircleMarkItem = Circle;
    CircleMark->SetStaticMesh(Circle->GetPreviewMesh());
    CircleMark->SetWorldScale3D(AInventoryItemActor::FitScale(*Circle, 6.f));
    AInventoryItemActor::ApplyLook(*CircleMark, *Circle);
  }
  // Flat side out of the back of the hand, top edge toward the fingers.
  const FVector Out = -Left.PalmNormal;
  const FVector Fingers = Left.Frame.GetAxisX();
  CircleMark->SetWorldLocationAndRotation(GetHandBack(2.8f), FRotationMatrix::MakeFromZX(Out, Fingers).Rotator());
  CircleMark->SetVisibility(true);
}

bool AIsdkSamplePawnClass::PayFor(const UInventoryItemDefinition* Circle, const FVector& Where)
{
  if (!Circle || Inventory->HasIngredients(Circle->Cost))
  {
    return true;
  }
  if (CircleFizzleSound)
  {
    UGameplayStatics::PlaySoundAtLocation(this, CircleFizzleSound, Where);
  }
  UE_LOG(LogTemp, Log, TEXT("%s fizzled: not enough ingredients"), *Circle->GetName());
  return false;
}

AActor* AIsdkSamplePawnClass::SpawnCircleSummon(const UInventoryItemDefinition* Circle, const FTransform& Where)
{
  UClass* Class = Circle && Circle->SummonClass ? Circle->SummonClass.Get() : nullptr;
  if (!Class)
  {
    Class = Circle && Circle->SummonMode != ECircleSummonMode::SurfaceTouch ? ASnapFireball::StaticClass()
                                                                         : AAlchemyWall::StaticClass();
  }
  if (Class->IsChildOf<ASnapFireball>())
  {
    // Fireballs take Power instead of scale, before BeginPlay builds their sprites.
    FTransform Unscaled = Where;
    Unscaled.SetScale3D(FVector::OneVector);
    const auto Launch = [&](float Angle)
    {
      FTransform Shot = Unscaled;
      Shot.SetRotation(Unscaled.GetRotation() * FRotator(0, Angle, 0).Quaternion());
      auto* Fireball = GetWorld()->SpawnActorDeferred<ASnapFireball>(Class, Shot, this, nullptr,
          ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
      if (Fireball)
      {
        Fireball->SetPower(Circle ? Circle->SummonPower : 1.f);
        Fireball->FinishSpawning(Shot);
      }
      return Fireball;
    };
    ASnapFireball* Center = Launch(0.f);
    if (Center && Circle && Circle->SummonMode == ECircleSummonMode::PalmVolley)
    {
      Launch(-16.f);
      Launch(16.f);
    }
    return Center;
  }
  FActorSpawnParameters Params;
  Params.Owner = this;
  AActor* Summoned = GetWorld()->SpawnActor<AActor>(Class, Where, Params);
  if (auto* Wall = Cast<AAlchemyWall>(Summoned); Wall && Circle && Circle->GetFName() == TEXT("DA_Platform"))
  {
    Wall->MarkPlatform();
  }
  return Summoned;
}

void AIsdkSamplePawnClass::UpdatePalmThrust(UInventoryItemDefinition* Circle)
{
  const UCameraComponent* Camera = FindComponentByClass<UCameraComponent>();
  const FRotator Aim = Camera ? Camera->GetComponentRotation() : GetViewRotation();
  const FVector Forward = FRotator(0, Aim.Yaw, 0).Vector();
  const FInventoryHand& Left = InventoryHands[0];
  const FInventoryHand& Right = InventoryHands[1];

  ThrustWait += LastDeltaSeconds;
  if (ThrustWait > 2.5f)
  {
    // The clap was spent without a push.
    const FVector Where = Camera ? Camera->GetComponentLocation() + Forward * 40.f : GetActorLocation();
    if (CircleFizzleSound)
    {
      UGameplayStatics::PlaySoundAtLocation(this, CircleFizzleSound, Where);
    }
    bWallReady = false;
    return;
  }
  if (!Left.bTracked || !Right.bTracked || LastDeltaSeconds <= 0.f)
  {
    bPreviousPalmsValid = false;
    ThrustFrames = 0;
    return;
  }

  const FVector Local[2] = {Left.Palm - GetActorLocation(), Right.Palm - GetActorLocation()};
  bool bPushing = bPreviousPalmsValid && FVector::Distance(Left.Palm, Right.Palm) <= 35.0;
  for (int32 Index = 0; Index < 2 && bPushing; ++Index)
  {
    const double Speed = FVector::DotProduct((Local[Index] - PreviousPalms[Index]) / LastDeltaSeconds, Forward);
    const double Facing = FVector::DotProduct(InventoryHands[Index].PalmNormal, Forward);
    bPushing = Speed >= 160.0 && Facing >= 0.5;
  }
  PreviousPalms[0] = Local[0];
  PreviousPalms[1] = Local[1];
  bPreviousPalmsValid = true;
  ThrustFrames = bPushing ? ThrustFrames + 1 : 0;
  if (ThrustFrames < 2)
  {
    return;
  }

  const FVector Origin = (Left.Palm + Right.Palm) * 0.5 + Forward * 15.f;
  bWallReady = false;
  if (!PayFor(Circle, Origin))
  {
    return;
  }
  if (SpawnCircleSummon(Circle, FTransform(Aim, Origin, Circle->SummonScale)))
  {
    Inventory->ConsumeIngredients(Circle->Cost);
  }
  else
  {
    bWallReady = true;  // Nothing appeared, so the clap is not spent.
    ThrustFrames = 0;
  }
}
