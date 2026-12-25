#include "IsdkSamplePawnClass.h"
#include "AlchemyBreak.h"
#include "FinisherWave.h"
#include "PillarBurst.h"
#include "Components/TextRenderComponent.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "GloveFX.h"
#include "WallSpike.h"
#include "StonePrison.h"
#include "StoneTechnique.h"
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
constexpr float CastDeadline = 5.f;
constexpr float CancelAt = .35f;
constexpr float PointAt = .15f; // Shorter is a finger on its way to another sign.
}

static TAutoConsoleVariable<float> CVarRingHold(TEXT("Alchemy.RingHold"), 1.f,
    TEXT("How long signs are held before the casting rings change. 1: normal, 2: twice as long, 0.5: half."));

static TAutoConsoleVariable<float> CVarWallReach(TEXT("Alchemy.WallReach"),1.8f,
    TEXT("Seconds to keep the mixed recipe while reaching toward a wall (0 disables)."));

static TAutoConsoleVariable<float> CVarFloorReach(TEXT("Alchemy.FloorReach"),1.8f,
    TEXT("Seconds to keep the mixed recipe while lowering a hand to the floor (0 disables)."));

AIsdkSamplePawnClass::ECastPose AIsdkSamplePawnClass::ReadPose(const FVector4& F, ECastPose Held)
{
  // Tip-to-palm distances normalized by wrist-to-knuckle length. Thumb is free.
  if (F.ContainsNaN()) return ECastPose::None;
  if (F.X>=.88 && FMath::Max3(F.Y,F.Z,F.W)<=.70) return ECastPose::Point;
  constexpr double Slack = .07;
  const bool bLong = F.X>=.88-Slack && F.Y>=.88-Slack;
  switch (Held)
  {
    case ECastPose::Break: if (FMath::Max(FMath::Max(F.X,F.Y),FMath::Max(F.Z,F.W))<=.72+Slack) return Held; break;
    case ECastPose::Attack: if (bLong && F.Z<=.70+Slack && F.W<=.70+Slack) return Held; break;
    case ECastPose::Prison: if (bLong && F.Z>=.81-Slack && F.W<=.66+Slack) return Held; break;
    case ECastPose::Create: if (bLong && F.Z>=.81-Slack && F.W>=.72-Slack) return Held; break;
    default: break;
  }
  if (FMath::Max(FMath::Max(F.X,F.Y),FMath::Max(F.Z,F.W)) <= .72) return ECastPose::Break;
  if (F.X >= .88 && F.Y >= .88)
  {
    if (F.Z <= .70 && F.W <= .70) return ECastPose::Attack;
    if (F.Z >= .81 && F.W <= .66) return ECastPose::Prison;
    if (F.Z >= .81 && F.W >= .72) return ECastPose::Create;
  }
  return ECastPose::None;
}

void AIsdkSamplePawnClass::InitCastRings()
{
  ReachSealSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Inventory/S_ReachSeal.S_ReachSeal"));
  CircleEquipSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Inventory/S_CircleEquip.S_CircleEquip"));
  CircleFizzleSound = LoadObject<USoundBase>(nullptr,TEXT("/Game/Inventory/S_CircleFizzle.S_CircleFizzle"));
  auto* Mesh = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
  auto* Circle = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Inventory/MI_CircleGeneric.MI_CircleGeneric"));
  auto* Stone = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Inventory/MI_CircleStone.MI_CircleStone"));
  auto* Arc = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Gloves/M_FlashFilament.M_FlashFilament"));
  auto Plane=[&](UMaterialInterface* Material)
  {
    auto* Part=NewObject<UStaticMeshComponent>(this);
    Part->SetupAttachment(GetRootComponent());
    Part->SetStaticMesh(Mesh);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCastShadow(false);
    Part->SetOnlyOwnerSee(true);
    Part->SetVisibility(false);
    Part->RegisterComponent();
    Part->CreateDynamicMaterialInstance(0,Material);
    return Part;
  };
  for (int32 I=0; I<2; ++I)
  {
    CastRings.Add(Plane(Circle));
    CastLinks.Add(Plane(Arc));
  }
  for (int32 I=0; I<2; ++I) CastRings.Add(Plane(Stone));
  TouchPreview=Plane(Circle);
  RecipeLabel=NewObject<UTextRenderComponent>(this);
  RecipeLabel->SetupAttachment(GetRootComponent());
  RecipeLabel->SetHorizontalAlignment(EHTA_Center);
  RecipeLabel->SetVerticalAlignment(EVRTA_TextCenter);
  RecipeLabel->SetWorldSize(2.25f);
  RecipeLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  RecipeLabel->SetCastShadow(false);
  RecipeLabel->SetOnlyOwnerSee(true);
  RecipeLabel->SetVisibility(false);
  RecipeLabel->RegisterComponent();
}

static void TintSeal(UStaticMeshComponent* Mesh, FLinearColor Color, float Glow)
{
  if (auto* Mat=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
  {
    Mat->SetVectorParameterValue(TEXT("Color"),Color);
    Mat->SetScalarParameterValue(TEXT("Glow"),Glow);
  }
}

void AIsdkSamplePawnClass::ShowCombination(const FCastHand (&Hands)[2], FVector Eye, bool bCancel)
{
  if (CastRings.Num()!=4) return;
  const auto* Recipe=Combination.Preview;
  const float Pulse=RecipePulse/.16f;
  // A brief lift settles into a steady glow while the confirmed pair is retained.
  float ReachGlow=0.f;
  if (Recipe && !bCancel && SurfaceReach.Hand!=INDEX_NONE)
  {
    const float Duration=FMath::Clamp((SurfaceReach.Normal.Z<.8 ? CVarWallReach : CVarFloorReach).GetValueOnGameThread(),0.f,4.f);
    const float Remaining=FMath::Min(Duration-SurfaceReach.Elapsed,CastDeadline-CastTime);
    const float FadeWindow=FMath::Clamp(Duration*.35f,.001f,.5f);
    ReachGlow=(1.f+.45f*(1.f-FMath::SmoothStep(0.f,.22f,SurfaceReach.Elapsed))) *
        FMath::SmoothStep(0.f,FadeWindow,Remaining);
  }
  const float Shrink=bCancel ? FMath::SmoothStep(PointAt,CancelAt,FMath::Max(PointHold[0],PointHold[1])) : 0.f;
  for (int32 I=0; I<2; ++I)
  {
    const auto& H=Hands[I];
    const bool Seen=H.Tracked && bWallReady && !bPalmsTogether;
    auto* Inner=CastRings[I].Get();
    auto* Outer=CastRings[I+2].Get();
    Inner->SetVisibility(Seen);
    Outer->SetVisibility(Seen && Recipe && !bCancel);
    if (!Seen) continue;
    FLinearColor Tint(.24f,.3f,.38f);
    switch (SurfaceReach.Hand!=INDEX_NONE ? SurfaceReach.Poses[I] : Signs[I].Pose)
    {
      case ECastPose::Create: Tint={.02f,.52f,1.f}; break;
      case ECastPose::Attack: Tint={.63f,.04f,1.f}; break;
      case ECastPose::Break: Tint={1.f,.025f,.012f}; break;
      case ECastPose::Prison: Tint={.025f,1.f,.29f}; break;
      default: break;
    }
    const FVector N=(Eye-H.Palm).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
    const FQuat Face=FRotationMatrix::MakeFromZ(N).ToQuat();
    TintSeal(Inner,bCancel ? FLinearColor::White : Tint,2.65f+Shrink+1.15f*ReachGlow);
    Inner->SetWorldTransform(FTransform(Face,H.Palm+N*3.,FVector(.155-.12*Shrink)));
    if (Outer->IsVisible())
    {
      TintSeal(Outer,Recipe->Color,2.8f+Pulse*2.f+1.9f*ReachGlow);
      const FQuat Spin(N,(I ? -1. : 1.)*CastTime*.96);
      Outer->SetWorldTransform(FTransform(Spin*Face,H.Palm+N*2.6,FVector(.235+.045*Pulse)));
    }
  }
  const FVector A=CastRings[0]->GetComponentLocation(), B=CastRings[1]->GetComponentLocation();
  const FVector Mid=(A+B)*.5;
  const double Gap=(B-A).Size();
  const bool Show=Recipe && !bCancel && Hands[0].Tracked && Hands[1].Tracked && Gap>10. && Gap<190.;
  for (auto& Link : CastLinks) Link->SetVisibility(Show);
  RecipeLabel->SetVisibility(Show);
  if (!Show) return;
  const FVector Toward=(Eye-Mid).GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector);
  const FQuat Facing=FRotationMatrix::MakeFromXZ(Toward,FVector::UpVector).ToQuat();
  RecipeLabel->SetWorldLocationAndRotation(Mid+Facing.GetAxisZ()*7.,Facing);
  if (DisplayedRecipe!=Recipe)
  {
    DisplayedRecipe=Recipe;
    RecipeLabel->SetText(FText::FromString(Recipe->Name));
    RecipeLabel->SetTextRenderColor(Recipe->Color.ToFColor(true));
    for (int32 I=0; I<2; ++I)
      if (auto* Mat=Cast<UMaterialInstanceDynamic>(CastLinks[I]->GetMaterial(0)))
      {
        Mat->SetScalarParameterValue(TEXT("Born"),GetWorld()->GetTimeSeconds());
        Mat->SetScalarParameterValue(TEXT("Ice"),Recipe->Color.B);
        Mat->SetScalarParameterValue(TEXT("Seed"),.39f*I);
      }
  }
  for (int32 I=0; I<2; ++I)
  {
    const auto Frame=FRotationMatrix::MakeFromXZ(I ? A-B : B-A,Toward);
    CastLinks[I]->SetWorldTransform(FTransform(Frame.ToQuat(),Mid,
        FVector(Gap*.01,FMath::Clamp(Gap*.002,.05,.16)*(I ? .62 : 1.),1.)));
  }
}

void AIsdkSamplePawnClass::EndCast()
{
  bPalmsTogether=bWallReady=false;
  PointHold[0]=PointHold[1]=0.f;
  bSampledPalm[0]=bSampledPalm[1]=false;
  CastTime=RecipePulse=ReachTime=ComboHold=0.f;
  Combination={};
  SurfaceReach={};
  DisplayedRecipe=nullptr;
  for (auto& Ring : CastRings) Ring->SetVisibility(false);
  for (auto& Link : CastLinks) Link->SetVisibility(false);
  if (RecipeLabel) RecipeLabel->SetVisibility(false);
  if (TouchPreview) TouchPreview->SetVisibility(false);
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
  auto* Wall=Cast<AAlchemyWall>(SpawnCircleSummon(nullptr,Placement));
  if (Wall && bWide) Wall->DisableCounter();
  return Wall!=nullptr;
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
  if (auto* Cage=Cast<AStonePrison>(Hit.GetActor()))
  {
    const FVector Strike=Motion.Into(Hit.ImpactNormal);
    if (Cage->GetOwner()!=this || Strike.IsNearlyZero()) return false;
    Cage->Shatter(Hit,Strike);
    return true;
  }
  auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
  if (!Wall || Wall->GetOwner()!=this || !Wall->IsFullyRaised() || Wall->IsPlatform()) return false;
  const FVector Punch = Motion.Into(Hit.ImpactNormal);
  if (Punch.IsNearlyZero() && !Wall->CanCounter(this)) return false;
  AAlchemyBreak::Break(*this,Hit,Punch);
  return true;
}

bool AIsdkSamplePawnClass::ExecuteRecipe(const FAlchemyRecipe& Recipe, const FHitResult& Hit, FVector Eye, FVector Look)
{
  using R=EAlchemyRecipe;
  switch (Recipe.Spell)
  {
    case R::GreatWall: return RaiseCover(Hit,true);
    case R::CounterWall: return RaiseCover(Hit,false);
    case R::StoneWave:
    case R::StonePrison:
      return AWallSpike::CastFrom(*this,Hit,Eye,Look,Recipe.Spell==R::StonePrison)!=nullptr;
    case R::StoneForest: return AWallSpike::CastForest(*this,Hit,Eye,Look);
    case R::StoneSpear:
    case R::StoneGolem:
    case R::StoneGuillotine:
    case R::GrandPrison:
      return AStoneTechnique::CastAt(*this,Recipe,Hit,Eye,Look);
    case R::Earthquake:
    {
      auto* Wave=GetWorld()->SpawnActor<AFinisherWave>(Hit.ImpactPoint+Hit.ImpactNormal*2.,
          FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator());
      if (!Wave) return false;
      Wave->SetOwner(this);
      Wave->Start(false,true);
      if (auto* FX=GetWorld()->SpawnActor<APillarBurst>(Hit.ImpactPoint,Wave->GetActorRotation()))
        FX->Emit(Hit.ImpactPoint,52.f,1,true);
      return true;
    }
    default: return false;
  }
}

void AIsdkSamplePawnClass::ProcessCasting(const FCastHand (&Hands)[2], float Dt)
{
  ComboTime=FMath::Max(0.f,ComboTime-Dt);
  RecipePulse=FMath::Max(0.f,RecipePulse-Dt);
  if (HasResult() || Health<=0.f || IsInventoryBusy() || ClapQuiet>0.f)
  {
    Punches[0]=Punches[1]={};
    ComboTime=0.f;
    Signs[0]=Signs[1]={};
    EndCast();
    return;
  }
  const float Hold=FMath::Clamp(CVarRingHold.GetValueOnGameThread(),.25f,3.f);
  for (int32 I=0; I<2; ++I)
  {
    // Punches need the fist as it is this frame. Only the rings wait.
    Punches[I].Sample(Hands[I],GetActorLocation(),Dt);
    Signs[I].Update(Hands[I].Pose,Hands[I].Tracked,Dt/Hold);
  }
  const bool Both=Hands[0].Tracked && Hands[1].Tracked;
  const FVector Mid=(Hands[0].Palm+Hands[1].Palm)*.5;
  if (Both)
  {
    const double Gap=FVector::Distance(Hands[0].Palm,Hands[1].Palm);
    if (Gap>14.) bPalmsTogether=false;
    if (!bPalmsTogether && Gap<=8. && FVector::Distance(Hands[0].Middle,Hands[1].Middle)<13.)
    {
      EndCast();
      bPalmsTogether=bWallReady=true;
      if (ClapSound) UGameplayStatics::PlaySoundAtLocation(this,ClapSound,Mid);
    }
  }
  const auto* Camera=FindComponentByClass<UCameraComponent>();
  const FVector View=Camera ? Camera->GetComponentLocation() : GetPawnViewLocation();
  const auto* Pair=Both ? FAlchemyRecipe::Resolve(Signs[0].Pose,Signs[1].Pose) : nullptr;
  if (!bWallReady)
  {
    for (int32 I=0; I<2; ++I)
      if (TryCounter(Hands[I],Punches[I],View)) return;
    // A successful counter still grants a clap-free follow-up, using the same two signs.
    ComboHold=ComboTime>0.f && Pair && Pair->Spell==EAlchemyRecipe::StoneWave ? ComboHold+Dt : 0.f;
    if (ComboHold<.1f) return;
    bWallReady=true;
    Combination.Age=ComboHold;
    Combination.Candidate=Pair;
  }
  ComboTime=0.f;
  CastTime+=Dt;
  if (CastTime>=CastDeadline) { EndCast(); return; }
  if (bPalmsTogether) return;
  if (TouchPreview) TouchPreview->SetVisibility(false);
  for (int32 I=0; I<2; ++I)
  {
    const bool Point=Hands[I].Tracked && Hands[I].Pose==ECastPose::Point;
    PointHold[I]=Point ? PointHold[I]+Dt : 0.f;
    if (Point) bWaitPointRelease[I]=true;
  }
  const int32 Pointer=PointHold[0]>PointHold[1] ? 0 : 1;
  if (PointHold[Pointer]>=PointAt)
  {
    // Keep a floor reach through a transient pointing pose. A deliberate
    // cancel still wins and cannot cast anything during its countdown.
    if (SurfaceReach.Hand==INDEX_NONE) Combination={};
    else SurfaceReach.Elapsed+=Dt;
    ReachTime=0.f;
    bSampledPalm[0]=bSampledPalm[1]=false;
    ShowCombination(Hands,View,true);
    if (PointHold[Pointer]>=CancelAt)
    {
      for (const auto& H : Hands)
        if (H.Tracked && Gloves) Gloves->DissolveRing(H.Palm,View);
      if (CircleFizzleSound)
        UGameplayStatics::PlaySoundAtLocation(this,CircleFizzleSound,Hands[Pointer].Palm,.7f,1.15f);
      EndCast();
    }
    return;
  }

  FCollisionQueryParams Query(SCENE_QUERY_STAT(AlchemyTouch),false,this);
  auto ValidSurface=[&](const FHitResult& Hit,const FAlchemyRecipe* ForRecipe)
  {
    if (!Hit.GetComponent() || Hit.bStartPenetrating || Hit.ImpactNormal.Z<-.3 ||
        Hit.GetComponent()->IsSimulatingPhysics() || Cast<AFireSentry>(Hit.GetActor()) ||
        Cast<AStonePrison>(Hit.GetActor()) || Cast<AWallSpike>(Hit.GetActor())) return false;
    if (ForRecipe->bFloorOnly && Hit.ImpactNormal.Z<.8) return false;
    if (const auto* Wall=Cast<AAlchemyWall>(Hit.GetActor()))
      return ForRecipe->Spell==EAlchemyRecipe::CounterWall && Wall->IsFullyRaised();
    return true;
  };
  const bool WasHolding=SurfaceReach.Hand!=INDEX_NONE;
  const float WallKeep=FMath::Clamp(CVarWallReach.GetValueOnGameThread(),0.f,4.f);
  const float Keep=FMath::Clamp(CVarFloorReach.GetValueOnGameThread(),0.f,4.f);
  const auto* Old=Combination.Preview;
  ReachTime=FMath::Max(0.f,ReachTime-Dt);
  for (int32 I=0; I<2; ++I)
  {
    const auto& H=Hands[I];
    const FVector Travel=H.Palm-PreviousPalmsCast[I];
    if (Old && !Old->bFloorOnly && WallKeep>0.f && SurfaceReach.Hand==INDEX_NONE && H.Tracked && bSampledPalm[I])
    {
      const FVector Delta=H.Palm-SurfaceReach.Start[I];
      if (Delta.SizeSquared2D()>=100. && FVector::DotProduct(Travel.GetSafeNormal2D(),Delta)>0.)
      {
        const FVector Axis=Delta.GetSafeNormal2D();
        FHitResult Wall;
        if (GetWorld()->LineTraceSingleByChannel(Wall,H.Palm-Axis*6.,H.Palm+Axis*110.,ECC_Visibility,Query) &&
            FMath::Abs(Wall.ImpactNormal.Z)<.3 && ValidSurface(Wall,Old) &&
            FVector::DotProduct(Delta,Wall.ImpactNormal)<=-10. && FVector::DotProduct(Travel,Wall.ImpactNormal)<0.)
          SurfaceReach.Begin(I,H.Palm,Wall.ImpactNormal);
      }
    }
    if (Old && Keep>0.f && SurfaceReach.Hand==INDEX_NONE && H.Tracked && bSampledPalm[I])
    {
      // A single small tracking jump is not a reach. Slow continuous descent
      // counts even before the last 48 cm and even if the fingers changed first.
      const double Drop=SurfaceReach.Start[I].Z-H.Palm.Z;
      if (Drop>=10. && Travel.Z<0. && (Drop+Travel.Z>=2. || Drop>=20.))
      {
        FHitResult Ground;
        if (GetWorld()->LineTraceSingleByChannel(Ground,H.Palm+FVector(0,0,5),H.Palm-FVector(0,0,185),
            ECC_Visibility,Query) && Ground.ImpactNormal.Z>=.8 && !Cast<AFireSentry>(Ground.GetActor()) &&
            !Cast<AAlchemyWall>(Ground.GetActor()) && !Cast<AWallSpike>(Ground.GetActor()) &&
            !Cast<AStonePrison>(Ground.GetActor()))
          SurfaceReach.Begin(I,H.Palm,FVector::UpVector);
      }
    }
    if (H.Tracked && bSampledPalm[I] && Dt>0.f && Dt<.1f && Travel.Size()>Dt*60. &&
        GetWorld()->LineTraceTestByChannel(H.Palm-Travel,H.Palm+Travel.GetSafeNormal()*48.,ECC_Visibility,Query))
      ReachTime=.1f;
    PreviousPalmsCast[I]=H.Palm;
    bSampledPalm[I]=H.Tracked;
  }
  if (SurfaceReach.Hand!=INDEX_NONE)
  {
    const auto& Reaching=Hands[SurfaceReach.Hand];
    if (!SurfaceReach.Hold(Reaching.Palm,Reaching.Tracked,Dt,SurfaceReach.Normal.Z<.8 ? WallKeep : Keep))
    {
      // Rebase after withdrawing or expiry so holding still cannot renew the timer.
      SurfaceReach.Hand=INDEX_NONE;
      for (int32 I=0; I<2; ++I) SurfaceReach.Start[I]=Hands[I].Palm;
      ReachTime=0.f;
    }
  }
  const bool KeepSurface=SurfaceReach.Hand!=INDEX_NONE;
  if (KeepSurface && !WasHolding && ReachSealSound)
    UGameplayStatics::PlaySound2D(this,ReachSealSound,.8f);
  // Keep the confirmed pair, not a partial change that was settling during the reach.
  if (KeepSurface && (Hands[0].Tracked || Hands[1].Tracked))
    Combination.Update(Old,true,false,Dt,Hold);
  else
    Combination.Update(Pair,Both,ReachTime>0.f,Dt,Hold);
  const auto* Recipe=Combination.Preview;
  if (Recipe!=Old)
  {
    SurfaceReach={};
    for (int32 I=0; I<2; ++I) SurfaceReach.Start[I]=Hands[I].Palm;
  }
  if (Recipe && Recipe==Pair && SurfaceReach.Hand==INDEX_NONE)
    for (int32 I=0; I<2; ++I) SurfaceReach.Poses[I]=Signs[I].Pose;
  if (Recipe && Recipe!=Old)
  {
    RecipePulse=.16f;
    if (CircleEquipSound) UGameplayStatics::PlaySoundAtLocation(this,CircleEquipSound,Mid,.48f,1.2f);
  }
  ShowCombination(Hands,View,false);
  if (!Recipe || (Both && Pair!=Recipe && !Combination.bReaching && !KeepSurface)) return;
  double Best=32.;
  for (int32 I=0; I<2; ++I)
  {
    const auto& H=Hands[I];
    if (!H.Tracked || (Signs[I].Pose==ECastPose::None && SurfaceReach.Hand!=I)) continue;
    const bool Fist=H.Pose==ECastPose::Break;
    const FVector Points[]={Fist ? H.Knuckle : H.Index,H.Middle,H.Palm};
    for (const FVector& Point : Points)
    {
      const FVector Start=Point+(View-Point).GetSafeNormal()*20.;
      FHitResult Hit;
      if (!GetWorld()->SweepSingleByChannel(Hit,Start,Point,FQuat::Identity,ECC_Visibility,
          FCollisionShape::MakeSphere(Fist ? 6.f : 4.f),Query) || !ValidSurface(Hit,Recipe)) continue;
      const FRotator Face=Camera ? Camera->GetComponentRotation() : GetViewRotation();
      const FVector Look=FRotator(0,Face.Yaw,0).Vector();
      if (!ExecuteRecipe(*Recipe,Hit,View,Look) && CircleFizzleSound)
        UGameplayStatics::PlaySoundAtLocation(this,CircleFizzleSound,Hit.ImpactPoint);
      EndCast();
      return;
    }
    if (!TouchPreview) continue;
    for (FVector Direction : {-FVector::UpVector,(H.Palm-View).GetSafeNormal()})
    {
      FHitResult Hit;
      if (!GetWorld()->LineTraceSingleByChannel(Hit,H.Palm,H.Palm+Direction*Best,ECC_Visibility,Query) ||
          !ValidSurface(Hit,Recipe)) continue;
      Best=Hit.Distance;
      TouchPreview->SetVisibility(true);
      TintSeal(TouchPreview,Recipe->Color,1.7f);
      TouchPreview->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Hit.ImpactNormal).ToQuat(),
          Hit.ImpactPoint+Hit.ImpactNormal*1.2,FVector(.3+.006*Best)));
    }
  }
}
