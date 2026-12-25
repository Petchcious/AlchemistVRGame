#include "IsdkSamplePawnClass.h"
#include "AlchemyBreak.h"
#include "AlchemyWall.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FireSentry.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InventoryItemActor.h"
#include "SnapBarrage.h"
#include "SnapFireball.h"
#include "WallSpike.h"
#include "StonePrison.h"
#include "StoneTechnique.h"
#include "WristPouch.h"

namespace
{
struct FTunnelVolley
{
  float Windup, Spacing, Repeat;
};
constexpr FTunnelVolley Patterns[] = {{4.f,.42f,8.f},{3.f,.28f,7.f},{2.2f,.18f,6.f}};
constexpr int32 WaveCount = UE_ARRAY_COUNT(Patterns);
constexpr float RestartSeconds = 1.2f;

// Plan a complete group before spawning. A blocked slot must never become a free win.
TArray<FTransform> FindFormation(AActor& Player, const UCameraComponent& View)
{
  UWorld* World = Player.GetWorld();
  FCollisionQueryParams Query(SCENE_QUERY_STAT(TunnelFormation),false,&Player);
  const FVector Start = View.GetComponentLocation()-FVector(0,0,28);
  TArray<FTransform> Spots;
  for (double Range : {600.,475.,370.})
  {
    for (float Angle : {0.f,21.f,-21.f,12.f,-12.f,34.f,-34.f,48.f,-48.f,62.f,-62.f})
    {
      const FVector Direction = FRotator(0,View.GetComponentRotation().Yaw+Angle,0).Vector();
      const FVector Point = Start+Direction*Range;
      FHitResult Floor;
      if (!World->LineTraceSingleByChannel(Floor,Point,Point-FVector(0,0,400),ECC_Visibility,Query)
          || Floor.ImpactNormal.Z<.8 || Cast<AAlchemyWall>(Floor.GetActor()) || Cast<AWallSpike>(Floor.GetActor())
          || Cast<AStonePrison>(Floor.GetActor())) continue;
      const FVector Chest = Floor.ImpactPoint+FVector(0,0,135);
      if (World->SweepTestByChannel(Start,Chest,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(32.f),Query)
          || World->OverlapBlockingTestByChannel(Chest-FVector(0,0,41),FQuat::Identity,ECC_Visibility,
              FCollisionShape::MakeCapsule(32.f,92.f),Query)) continue;
      // Every shooter needs a separate firing lane, even at different ranges.
      if (Spots.ContainsByPredicate([&](const FTransform& Other)
          { return FVector::DotProduct(-Other.GetUnitAxis(EAxis::X),Direction)>.985; })) continue;
      Spots.Emplace((-Direction).Rotation(),Chest);
      if (Spots.Num()==3) return Spots;
    }
  }
  return {};
}
}

bool AIsdkSamplePawnClass::HasLiveEnemy() const
{
  return Sentries.ContainsByPredicate([](const auto& Enemy)
      { return IsValid(Enemy.Get()) && !Enemy->IsDefeated(); });
}

void AIsdkSamplePawnClass::ClearWave()
{
  // Leave the player's finishing shot alive for its delayed explosion and ragdoll.
  for (TActorIterator<ASnapFireball> It(GetWorld()); It; ++It)
    if (It->IsHostile() && Sentries.Contains(Cast<AFireSentry>(It->GetOwner()))) It->Destroy();
  for (TActorIterator<AAlchemyWall> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this && !It->IsPlatform()) It->Destroy();
  for (TActorIterator<AWallSpike> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this) It->Destroy();
  for (TActorIterator<AStonePrison> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this) It->Destroy();
  for (TActorIterator<AStoneTechnique> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this) It->Destroy();
  ComboTime = 0.f;
  EndCast();
  Barrage->Clear();
  Volley.Reset();
  RecentSnap.Reset();
}

void AIsdkSamplePawnClass::RestartWaves()
{
  ClearWave();
  for (TActorIterator<ASnapFireball> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this) It->Destroy();
  for (TActorIterator<AAlchemyBreak> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this) It->Destroy();
  for (TActorIterator<AInventoryItemActor> It(GetWorld()); It; ++It)
    if (It->GetOwner()==this && It->GetItem()==Sulfur) It->Destroy();
  for (auto& Enemy : Sentries)
    if (IsValid(Enemy.Get())) Enemy->Destroy();
  Sentries.Reset();
  LoadStarterInventory();
  Health = 100.f;
  WaveIndex = 0;
  WavePhase = EWavePhase::Ready;
  WaveDelay = 2.f;
  RestartHold = RespawnDelay = 0.f;
  bRestartArmed = false;
  ClapQuiet = .5f;
  if (HealthLabel) HealthLabel->SetVisibility(false);
}

void AIsdkSamplePawnClass::UpdateRestart(const FCastHand (&Hands)[2], float Dt)
{
  const auto* PC = Cast<APlayerController>(GetController());
  const bool Both = Hands[0].Tracked && Hands[1].Tracked;
  const double Gap = FVector::Dist(Hands[0].Palm,Hands[1].Palm);
  if (Both && Gap>20.) bRestartArmed = true;
  RestartHold = Both && bRestartArmed && Gap<12. ? RestartHold+FMath::Min(Dt,.1f) : 0.f;
  if (RestartHold>=RestartSeconds || (PC && PC->WasInputKeyJustPressed(EKeys::R))) RestartWaves();
}

void AIsdkSamplePawnClass::UpdateWaves(UCameraComponent* View, float Dt)
{
  if (!View || !HealthLabel) return;
  auto Display = [&](const FString& Message,FColor Color,bool Center=false)
  {
    if (HealthLabel->Text.ToString()==Message && HealthLabel->TextRenderColor==Color && HealthLabel->IsVisible()) return;
    const FVector Offset(120,0,Center ? -6. : -31.);
    HealthLabel->SetRelativeLocationAndRotation(Offset,(-Offset).Rotation());
    HealthLabel->SetWorldSize(Center ? 4.5f : 3.2f);
    HealthLabel->SetTextRenderColor(Color);
    HealthLabel->SetText(FText::FromString(Message));
    HealthLabel->SetVisibility(true);
  };
  const FColor Gold(255,215,94), Mint(110,255,205), Red(255,93,68);
  auto ShowOpening = [&]()
  {
    Display(FString::Printf(TEXT("WAVE %d/%d    |    BLOCK & COUNTER    |    HP %.0f"),
        WaveIndex+1,WaveCount,Health),Health<=40.f ? Red : Mint);
  };
  if (WavePhase==EWavePhase::Fighting)
  {
    WaveDelay = FMath::Max(0.f,WaveDelay-Dt);
    int32 Alive = 0;
    for (auto& Enemy : Sentries)
      if (IsValid(Enemy.Get()) && !Enemy->IsDefeated()) ++Alive;
    if (Health>0.f && Alive>0)
    {
      if (WaveDelay>0.f && Alive==3)
      {
        ShowOpening();
        return;
      }
      Display(FString::Printf(TEXT("WAVE %d/%d    |    %d LEFT    |    HP %.0f"),
          WaveIndex+1,WaveCount,Alive,Health),Health<=40.f ? Red : Mint);
      return;
    }
    ClearWave();
    if (Health<=0.f) WavePhase = EWavePhase::Lost;
    else if (WaveIndex+1==WaveCount) WavePhase = EWavePhase::Won;
    else
    {
      WavePhase = EWavePhase::Break;
      WaveDelay = 4.f;
    }
    if (HasResult())
    {
      for (auto& Enemy : Sentries)
        if (IsValid(Enemy.Get()) && !Enemy->IsDefeated()) Enemy->Destroy();
      for (auto& Ring : GripRings) Ring->SetVisibility(false);
      if (Pouch) Pouch->HidePouch();
      bPouchOpen = bWalking = false;
      for (int32 I=0; I<2; ++I)
      {
        if (IsHolding(I)) EndPinch(I);
        PullHands[I] = {};
        FistWalks[I] = {};
      }
    }
    Dt = 0.f;
  }
  if (HasResult())
  {
    const bool Win = WavePhase==EWavePhase::Won;
    const FString Prompt = RestartHold>0.f
        ? FString::Printf(TEXT("RESTART   %d%%"),FMath::RoundToInt(100.f*RestartHold/RestartSeconds))
        : (bRestartArmed ? TEXT("Hold palms together 1.2s  /  R") : TEXT("Spread hands, then hold together  /  R"));
    Display(FString::Printf(TEXT("%s    |    WAVE %d/%d\n%s"),Win ? TEXT("VICTORY") : TEXT("DEFEAT"),
        WaveIndex+1,WaveCount,*Prompt),Win ? Mint : Red,true);
    return;
  }

  WaveDelay -= Dt;
  if (WaveDelay>0.f)
  {
    if (WavePhase==EWavePhase::Break)
      Display(FString::Printf(TEXT("WAVE %d CLEAR    |    NEXT %d    |    HP %.0f"),
          WaveIndex+1,FMath::CeilToInt(WaveDelay),Health),Gold);
    else if (WaveIndex==0 && WaveDelay>.5f)
      Display(FString::Printf(TEXT("MOVE NEAR A WALL    |    WAVE 1 IN %d"),FMath::CeilToInt(WaveDelay)),Mint);
    return;
  }
  if (WavePhase==EWavePhase::Break)
  {
    ++WaveIndex;
    WavePhase = EWavePhase::Ready;
  }
  const TArray<FTransform> Spots = FindFormation(*this,*View);
  Sentries.Reset();
  FActorSpawnParameters Params;
  Params.Owner = this;
  const auto& Pattern = Patterns[WaveIndex];
  for (const FTransform& Spot : Spots)
  {
    auto* Enemy = GetWorld()->SpawnActor<AFireSentry>(AFireSentry::StaticClass(),Spot,Params);
    if (!Enemy) break;
    Enemy->StartVolley(Pattern.Windup+Pattern.Spacing*Sentries.Num(),Pattern.Repeat);
    Sentries.Add(Enemy);
  }
  if (Sentries.Num()!=3)
  {
    for (auto& Enemy : Sentries) Enemy->Destroy();
    Sentries.Reset();
    WaveDelay = .5f;
    Display(TEXT("Face the open tunnel"),Gold);
    return;
  }
  WavePhase = EWavePhase::Fighting;
  WaveDelay = 1.5f;
  ShowOpening();
}
