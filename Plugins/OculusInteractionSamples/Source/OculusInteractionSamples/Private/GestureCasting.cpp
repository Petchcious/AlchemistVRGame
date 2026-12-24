#include "IsdkSamplePawnClass.h"
#include "AlchemyBreak.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "GloveFX.h"
#include "WallSpike.h"
#include "VRMannequin.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
constexpr float UnlockAt = .15f;
constexpr float CancelAt = .45f;
}

AIsdkSamplePawnClass::ECastPose AIsdkSamplePawnClass::ReadPose(const FVector4& F)
{
  // Tip-to-palm distances normalized by wrist-to-knuckle length. Thumb is free.
  if (F.ContainsNaN()) return ECastPose::None;
  if (F.X>=.88 && FMath::Max3(F.Y,F.Z,F.W)<=.70) return ECastPose::Point;
  if (FMath::Max(FMath::Max(F.X,F.Y),FMath::Max(F.Z,F.W)) <= .72) return ECastPose::Break;
  if (F.X >= .88 && F.Y >= .88)
  {
    if (F.Z <= .70 && F.W <= .70) return ECastPose::Attack;
    if (F.Z >= .81 && F.W >= .72) return ECastPose::Create;
  }
  return ECastPose::None;
}

void AIsdkSamplePawnClass::InitCastRings()
{
  CircleEquipSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Inventory/S_CircleEquip.S_CircleEquip"));
  CircleFizzleSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Inventory/S_CircleFizzle.S_CircleFizzle"));
  auto* Mesh = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
  auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Inventory/MI_CircleGeneric.MI_CircleGeneric"));
  for (int32 I=0; I<2; ++I)
  {
    auto* Preview = NewObject<UStaticMeshComponent>(this);
    Preview->SetupAttachment(GetRootComponent());
    Preview->SetStaticMesh(Mesh);
    Preview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Preview->SetCastShadow(false);
    Preview->SetOnlyOwnerSee(true);
    Preview->SetVisibility(false);
    Preview->RegisterComponent();
    Preview->CreateDynamicMaterialInstance(0,Material);
    CastRings.Add(Preview);
  }
}

void AIsdkSamplePawnClass::ShowCast(int32 Side, ECastPose Pose, FVector Palm, FVector Eye)
{
  if (!CastRings.IsValidIndex(Side)) return;
  auto* Ring = CastRings[Side].Get();
  Ring->SetVisibility(Pose != ECastPose::None);
  if (!Ring->IsVisible()) return;
  FLinearColor Tint;
  switch (Pose)
  {
    case ECastPose::Point: Tint = FLinearColor::White; break;
    case ECastPose::Attack: Tint = FLinearColor(.63f,.04f,1.f); break;
    case ECastPose::Break: Tint = FLinearColor(1.f,.025f,.012f); break;
    case ECastPose::GreatWall: Tint = FLinearColor(1.f,.56f,.035f); break;
    default: Tint = FLinearColor(.02f,.52f,1.f); break;
  }
  const float Shrink = Pose==ECastPose::Point ?
      FMath::SmoothStep(UnlockAt,CancelAt,FMath::Max(PointHold[0],PointHold[1])) : 0.f;
  const bool bLocked = Pose==LockedPower;
  const float Pulse = bLocked ? LockFlash/.16f : 0.f;
  if (auto* Mat = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(0)))
  {
    Mat->SetVectorParameterValue(TEXT("Color"),Tint);
    Mat->SetScalarParameterValue(TEXT("Glow"),bLocked ? 3.2f+Pulse*3.f : 2.6f+Shrink*1.6f);
  }
  const FVector Normal = (Eye-Palm).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
  Ring->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Normal).ToQuat(),
      Palm+Normal*3.,FVector((Pose == ECastPose::GreatWall ? .245 : bLocked ? .225 : .19)+.05*Pulse-.14*Shrink)));
}

void AIsdkSamplePawnClass::EndCast()
{
  bPalmsTogether = bWallReady = false;
  PointHold[0] = PointHold[1] = 0.f;
  ResetSelection();
}

void AIsdkSamplePawnClass::ResetSelection()
{
  RestingPose[0] = RestingPose[1] = ECastPose::None;
  LockedPower = ECastPose::None;
  SelectorHand = INDEX_NONE;
  PalmHold[0] = PalmHold[1] = GoldHold = 0.f;
  LockFlash = 0.f;
  FirstPalm = INDEX_NONE;
  FirstFloor = FHitResult();
  CastTime = PairTime = 0.f;
  CastCandidate[0] = CastCandidate[1] = ECastPose::None;
  PoseAge[0] = PoseAge[1] = 0.f;
}

bool AIsdkSamplePawnClass::RaiseCover(const FHitResult& Hit, bool bWide)
{
  auto* Camera = FindComponentByClass<UCameraComponent>();
  const FVector View = Camera ? Camera->GetComponentLocation() : GetPawnViewLocation();
  const FQuat Rotation = AAlchemyWall::PlacementRotation(Hit.ImpactNormal,
      Camera ? Camera->GetComponentQuat() : GetViewRotation().Quaternion());
  FTransform Placement(Rotation,Hit.ImpactPoint,bWide ? FVector(2.,1.5,1.35) : FVector::OneVector);
  const FVector Torso = Body && Body->GetSkinnedAsset() ? Body->GetComponentLocation() : View;
  const FVector SafeBase = AAlchemyWall::ClearPlayer(Placement,View,Torso);
  if (!SafeBase.Equals(Hit.ImpactPoint,.01))
  {
    const FVector Probe = Hit.ImpactNormal.Z > .7 ? FVector::UpVector*100. : Hit.ImpactNormal*8.;
    FHitResult Support;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CastSupport),false,this);
    if (!Hit.GetComponent() || !Hit.GetComponent()->LineTraceComponent(Support,SafeBase+Probe,SafeBase-Probe,Query)
        || FVector::DotProduct(Support.ImpactNormal,Hit.ImpactNormal)<.95) return false;
    Placement.SetLocation(Support.ImpactPoint);
  }
  return SpawnCircleSummon(nullptr,Placement) != nullptr;
}

// Existing Blueprint input supplies no ring/pinky tracking. Treat it as open palm.
void AIsdkSamplePawnClass::UpdateAlchemyHands(const TArray<FVector>& Palms,
    const TArray<FVector>& IndexTips, const TArray<FVector>& MiddleTips)
{
  if (Palms.Num()>2 || Palms.Num()!=IndexTips.Num() || Palms.Num()!=MiddleTips.Num()) return;
  FCastHand Hands[2];
  for (int32 I=0; I<Palms.Num(); ++I)
    Hands[I] = {true,Palms[I],IndexTips[I],MiddleTips[I],Palms[I],ECastPose::Create};
  ProcessCasting(Hands,LastDeltaSeconds>0.f ? LastDeltaSeconds : 1.f/72.f);
}

void AIsdkSamplePawnClass::FPunchMotion::Sample(const FCastHand& Hand, FVector Origin, float Dt)
{
  // The pawn can move during grab-pull. Measure the knuckle in the player's frame.
  if (!Hand.Tracked || Hand.Pose!=ECastPose::Break || Hand.Knuckle.ContainsNaN())
  {
    *this = {};
    return;
  }
  const FVector Here = Hand.Knuckle-Origin;
  Travel = Here-Previous;
  Previous = Here;
  if (!bValid || Dt<=UE_SMALL_NUMBER || Dt>.08f || Travel.Size()>850.*Dt)
  {
    Travel = Velocity = FVector::ZeroVector;
    bValid = true;
    return;
  }
  const FVector Instant = Travel/Dt;
  // Smooth jitter, but do not carry the wind-up through a reversal.
  const double Alpha = FVector::DotProduct(Velocity,Instant)>0. ? 1.-FMath::Exp(-Dt/.025) : 1.;
  Velocity = FMath::Lerp(Velocity,Instant,Alpha);
}

FVector AIsdkSamplePawnClass::FPunchMotion::Into(FVector Normal) const
{
  if (Velocity.SizeSquared()<FMath::Square(85.) || FVector::DotProduct(Travel,Normal)>=0. ||
      FVector::DotProduct(Velocity,Normal)>-55.) return FVector::ZeroVector;
  return Velocity.GetClampedToMaxSize(350.);
}

bool AIsdkSamplePawnClass::TryCounter(const FCastHand& Hand, const FPunchMotion& Motion, FVector View)
{
  if (!Hand.Tracked || Hand.Pose!=ECastPose::Break) return false;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(CounterPunch),false,this);
  FHitResult Hit;
  // Sweep the real travel segment first so a fast fist cannot tunnel through the slab.
  const FVector Start = Motion.Travel.SizeSquared()>FMath::Square(12.)
      ? Hand.Knuckle-Motion.Travel : Hand.Knuckle+(View-Hand.Knuckle).GetSafeNormal()*24.;
  if (!GetWorld()->SweepSingleByChannel(Hit,Start,Hand.Knuckle,FQuat::Identity,ECC_Visibility,
      FCollisionShape::MakeSphere(6.f),Query) || Hit.bStartPenetrating) return false;
  auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
  if (!Wall || Wall->GetOwner()!=this || !Wall->IsFullyRaised() || Wall->IsPlatform()) return false;
  const FVector Punch = Motion.Into(Hit.ImpactNormal);
  if (Punch.IsNearlyZero() && !Wall->CanCounter(this)) return false;
  AAlchemyBreak::Break(*this,Hit,Punch);
  return true;
}

void AIsdkSamplePawnClass::ProcessCasting(const FCastHand (&Hands)[2], float Dt)
{
  ComboTime = FMath::Max(0.f,ComboTime-Dt);
  FeedbackTime = FMath::Max(0.f,FeedbackTime-Dt);
  LockFlash = FMath::Max(0.f,LockFlash-Dt);
  if (HasResult() || Health<=0.f || IsInventoryBusy() || ClapQuiet>0.f)
  {
    Punches[0] = Punches[1] = {};
    ComboTime = 0.f;
    EndCast();
    FeedbackTime=0.f;
    for (auto& Ring : CastRings) Ring->SetVisibility(false);
    return;
  }
  for (int32 I=0; I<2; ++I) Punches[I].Sample(Hands[I],GetActorLocation(),Dt);
  const bool Both = Hands[0].Tracked && Hands[1].Tracked;
  if (Both)
  {
    const double Gap = FVector::Distance(Hands[0].Palm,Hands[1].Palm);
    if (Gap>14.) bPalmsTogether = false;
    if (!bPalmsTogether && Gap<=8. && FVector::Distance(Hands[0].Middle,Hands[1].Middle)<13.)
    {
      // Refresh the deadline without changing the shared power.
      const ECastPose PreviousLock = LockedPower;
      const int32 PreviousSelector = SelectorHand;
      EndCast();
      LockedPower = PreviousLock;
      SelectorHand = PreviousSelector;
      bPalmsTogether = bWallReady = true;
      FeedbackTime = 0.f;
      if (ClapSound) UGameplayStatics::PlaySoundAtLocation(this,ClapSound,(Hands[0].Palm+Hands[1].Palm)*.5);
    }
  }
  const auto* Camera = FindComponentByClass<UCameraComponent>();
  const FVector View = Camera ? Camera->GetComponentLocation() : GetPawnViewLocation();
  if (bWallReady) ComboTime = 0.f;
  if (!bWallReady)
  {
    for (int32 I=0; I<2; ++I)
    {
      if (TryCounter(Hands[I],Punches[I],View)) break;
      ComboHold[I] = ComboTime>0.f && Hands[I].Tracked && Hands[I].Pose==ECastPose::Attack
          ? ComboHold[I]+Dt : 0.f;
      if (ComboHold[I]<.2f) continue;
      EndCast();
      bWallReady = true;
      LockedPower = ECastPose::Attack;
      SelectorHand = I;
      LockFlash = .16f;
      ComboTime = 0.f;
      if (CircleEquipSound) UGameplayStatics::PlaySoundAtLocation(this,CircleEquipSound,Hands[I].Palm,.65f,1.2f);
      break;
    }
  }
  if (!bWallReady || bPalmsTogether)
  {
    for (int32 I=0; I<2; ++I)
      ShowCast(I,FeedbackTime>0.f && Hands[I].Tracked ? ECastPose::GreatWall : ECastPose::None,Hands[I].Palm,View);
  }
  if (!bWallReady) return;
  CastTime += Dt;
  if (CastTime>4.f) { EndCast(); return; }
  if (bPalmsTogether) return;

  // Never transfer hold time between hands or through a tracking gap.
  const float Previous = FMath::Max(PointHold[0],PointHold[1]);
  for (int32 I=0; I<2; ++I)
  {
    const bool Pointing = Hands[I].Tracked && Hands[I].Pose==ECastPose::Point;
    PointHold[I] = Pointing ? PointHold[I]+Dt : 0.f;
    if (Pointing) bWaitPointRelease[I]=true;
  }
  const int32 Pointer = PointHold[0]>=PointHold[1] ? 0 : 1;
  const float Held = PointHold[Pointer];
  if (Held>0.f)
  {
    // Pause touch resolution even during the short recognition window.
    if (Previous<UnlockAt && Held>=UnlockAt)
    {
      ResetSelection();
      if (Held<CancelAt && CircleEquipSound)
        UGameplayStatics::PlaySoundAtLocation(this,CircleEquipSound,Hands[Pointer].Palm,.55f,1.55f);
    }
    if (Held>=CancelAt)
    {
      for (int32 I=0; I<2; ++I)
      {
        if (Hands[I].Tracked && Gloves) Gloves->DissolveRing(Hands[I].Palm,View);
        ShowCast(I,ECastPose::None,Hands[I].Palm,View);
      }
      if (CircleFizzleSound)
        UGameplayStatics::PlaySoundAtLocation(this,CircleFizzleSound,Hands[Pointer].Palm,.7f,1.15f);
      EndCast();
      return;
    }
    for (int32 I=0; I<2; ++I)
    {
      // A resting hand must not immediately spend the new selection on release.
      if (Held>=UnlockAt && Hands[I].Tracked) RestingPose[I]=Hands[I].Pose;
      const ECastPose Preview = Held>=UnlockAt ? ECastPose::Point : LockedPower;
      ShowCast(I,Hands[I].Tracked ? Preview : ECastPose::None,Hands[I].Palm,View);
    }
    return;
  }

  FCollisionQueryParams Query(SCENE_QUERY_STAT(AlchemyTouch),false,this);
  FHitResult Hits[2];
  bool Contact[2] = {};
  // An ordinary clap separates with palms facing inward. Require deliberate
  // orientation for cover locks, but keep quick touches orientation-independent.
  const FVector Forward = Camera ? Camera->GetForwardVector() : GetViewRotation().Vector();
  bool Down[2] = {};
  for (int32 I=0; I<2; ++I)
  {
    const auto& H = Hands[I];
    if (H.Tracked && H.Pose!=RestingPose[I]) RestingPose[I]=ECastPose::None;
    const ECastPose Pose = H.Tracked && H.Pose!=RestingPose[I] ? H.Pose : ECastPose::None;
    if (CastCandidate[I]!=Pose) { CastCandidate[I]=Pose; PoseAge[I]=0.f; }
    PoseAge[I]+=Dt;
    Down[I] = Pose==ECastPose::Create && H.PalmNormal.Z<-.55;
    const bool Present = Down[I] || (Pose==ECastPose::Create && FVector::DotProduct(H.PalmNormal,Forward)>.6);
    PalmHold[I] = Present ? PalmHold[I]+Dt : 0.f;
  }
  const bool BothDown = Down[0] && Down[1];
  GoldHold = BothDown ? GoldHold+Dt : 0.f;
  if (LockedPower==ECastPose::None && FirstPalm==INDEX_NONE)
  {
    auto Lock = [&](ECastPose Power,int32 Hand)
    {
      LockedPower=Power;
      SelectorHand=Hand;
      CastTime=0.f;
      LockFlash=.16f;
      const FVector Where=Hand==INDEX_NONE ? (Hands[0].Palm+Hands[1].Palm)*.5 : Hands[Hand].Palm;
      if (CircleEquipSound) UGameplayStatics::PlaySoundAtLocation(this,CircleEquipSound,Where,.65f,1.2f);
    };
    if (GoldHold>=.25f) Lock(ECastPose::GreatWall,INDEX_NONE);
    // Give explicit finger signs priority over the other hand's open palm.
    for (ECastPose Power : {ECastPose::Attack,ECastPose::Break,ECastPose::Create})
    {
      if (LockedPower!=ECastPose::None) break;
      for (int32 I=0; I<2; ++I)
      {
        if (CastCandidate[I]!=Power) continue;
        if (Power==ECastPose::Create)
        {
          if (BothDown || PalmHold[I]<.35f || CastCandidate[1-I]==ECastPose::Attack ||
              CastCandidate[1-I]==ECastPose::Break) continue;
        }
        else if (PoseAge[I]<.2f) continue;
        Lock(Power,I);
        break;
      }
    }
  }
  const bool Locked = LockedPower!=ECastPose::None;
  for (int32 I=0; I<2; ++I)
  {
    const auto& H = Hands[I];
    const ECastPose Pose = Locked ? LockedPower : CastCandidate[I];
    if (!H.Tracked || (!Locked && (Pose==ECastPose::None || PoseAge[I]<.055f)))
    {
      ShowCast(I,ECastPose::None,H.Palm,View);
      continue;
    }
    ShowCast(I,!Locked && BothDown ? ECastPose::GreatWall : Pose,H.Palm,View);
    if (H.Pose==ECastPose::None) continue;
    const bool Fist = H.Pose==ECastPose::Break;
    const FVector Points[] = {Fist ? H.Knuckle : H.Index,H.Middle,H.Palm};
    for (const FVector& Point : Points)
    {
      const FVector Start = Point+(View-Point).GetSafeNormal()*20.;
      FHitResult Hit;
      if (!GetWorld()->SweepSingleByChannel(Hit,Start,Point,FQuat::Identity,ECC_Visibility,
          FCollisionShape::MakeSphere(Fist ? 6.f : 4.f),Query) || Hit.bStartPenetrating ||
          Hit.ImpactNormal.Z<-.3 || !Hit.GetComponent() || Hit.GetComponent()->IsSimulatingPhysics() ||
          Cast<AFireSentry>(Hit.GetActor())) continue;
      const auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
      if (Wall && (!Wall->IsFullyRaised() || Pose==ECastPose::Attack)) continue;
      Hits[I] = Hit;
      Contact[I] = true;
      break;
    }
  }
  if (!Locked && Both && CastCandidate[0]==ECastPose::Create && CastCandidate[1]==ECastPose::Create &&
      PoseAge[0]>=.055f && PoseAge[1]>=.055f)
  {
    bool bNearFloor = true;
    for (const auto& H : Hands)
    {
      FHitResult Ground;
      if (!GetWorld()->LineTraceSingleByChannel(Ground,H.Palm+FVector(0,0,6),H.Palm-FVector(0,0,24),
          ECC_Visibility,Query) || Ground.ImpactNormal.Z<.8) bNearFloor=false;
    }
    if (bNearFloor)
      for (int32 J=0; J<2; ++J) ShowCast(J,ECastPose::GreatWall,Hands[J].Palm,View);
  }
  // A locked cover casts on the first touch from either hand.
  if (LockedPower==ECastPose::Create || LockedPower==ECastPose::GreatWall)
  {
    const bool Wide = LockedPower==ECastPose::GreatWall;
    for (int32 I=0; I<2; ++I)
    {
      if (!Contact[I] || (Wide && Hits[I].ImpactNormal.Z<.8)) continue;
      if (!RaiseCover(Hits[I],Wide)) continue;
      if (Wide) FeedbackTime=.32f;
      EndCast();
      break;
    }
    return;
  }
  // A deliberate fist or two-finger touch takes priority over a resting palm.
  for (int32 I=0; I<2; ++I)
  {
    const ECastPose Power = Locked ? LockedPower : CastCandidate[I];
    if (!Contact[I] || Power==ECastPose::Create) continue;
    if (Power==ECastPose::Break)
      AAlchemyBreak::Break(*this,Hits[I],Punches[I].Into(Hits[I].ImpactNormal));
    else if (!AWallSpike::CastFrom(*this,Hits[I],View,Camera ? Camera->GetForwardVector() : GetViewRotation().Vector())
        && CircleFizzleSound)
      UGameplayStatics::PlaySoundAtLocation(this,CircleFizzleSound,Hits[I].ImpactPoint);
    EndCast();
    return;
  }
  for (int32 I=0; I<2; ++I)
  {
    if (!Contact[I]) continue;
    if (Hits[I].ImpactNormal.Z<.8)
    {
      if (RaiseCover(Hits[I],false)) EndCast();
      return;
    }
    if (FirstPalm==INDEX_NONE)
    {
      FirstPalm=I;
      FirstFloor=Hits[I];
      PairTime=0.f;
    }
    else if (FirstPalm!=I && FMath::Abs(FirstFloor.ImpactPoint.Z-Hits[I].ImpactPoint.Z)<15.)
    {
      const FVector Center=(FirstFloor.ImpactPoint+Hits[I].ImpactPoint)*.5;
      FHitResult Floor;
      if (GetWorld()->LineTraceSingleByChannel(Floor,Center+FVector(0,0,16),Center-FVector(0,0,16),
          ECC_Visibility,Query) && Floor.ImpactNormal.Z>=.8 && RaiseCover(Floor,true))
      {
        for (int32 J=0; J<2; ++J) ShowCast(J,ECastPose::GreatWall,Hands[J].Palm,View);
        FeedbackTime=.32f;
        EndCast();
        return;
      }
    }
  }
  if (FirstPalm!=INDEX_NONE && (PairTime+=Dt)>=.15f)
  {
    if (FirstFloor.GetComponent() && RaiseCover(FirstFloor,false)) EndCast();
    else FirstPalm=INDEX_NONE;
  }
}
