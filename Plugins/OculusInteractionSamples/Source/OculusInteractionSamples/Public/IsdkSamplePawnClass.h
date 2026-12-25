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

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Tools/IsdkConsoleParser.h"
#include "FistWalk.h"
#include "AlchemyRecipe.h"
#include "ThrowTracker.h"

#include "IsdkSamplePawnClass.generated.h"

class UEnhancedInputComponent;
class UIsdkHandMeshComponent;
class USoundBase;
struct FFingerSnapGesture;
class AInventoryItemActor;
class AWristPouch;
class UInventoryComponent;
class UGloveFX;
class USnapBarrage;
struct FBarrageMark;

UCLASS()
class OCULUSINTERACTIONSAMPLES_API AIsdkSamplePawnClass : public APawn, public IIsdkConsoleReceiver
{
  GENERATED_BODY()

 public:
  // Sets default values for this pawn's properties
  AIsdkSamplePawnClass();
  virtual ~AIsdkSamplePawnClass() override;
  // Signed offset from the tracked origin in cm. Zero restores the original height.
  UFUNCTION(Exec)
  void VRHeightOffset(float Centimeters);
  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
  float Health = 100.f;
  void OnCounterHit();
  virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* ControllerInstigator, AActor* Causer) override;

  // World-space palms and their matching fingertip samples, one entry per tracked hand.
  UFUNCTION(BlueprintCallable, Category="Alchemy")
  void UpdateAlchemyHands(const TArray<FVector>& Palms, const TArray<FVector>& IndexTips,
                          const TArray<FVector>& MiddleTips);

  UFUNCTION(BlueprintCallable, Category="Alchemy")
  void UpdateFistWalk(bool bRightHand, bool bTracked, FVector WristWorld, float CurlDistance,
                      float ThumbUp, float DeltaSeconds);

  // Plays the snap and fires, unless the glove is wet. Returns whether fire came out.
  UFUNCTION(BlueprintCallable, Category="Alchemy")
  bool TrySnap(FVector SnapLocation, bool bLeft);

  // Aims, keeps and shows the marks, and sends off a running volley.
  UFUNCTION(BlueprintCallable, Category="Alchemy")
  void UpdateBarrage(float DeltaSeconds);

  // Called to bind functionality to input
  virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

 protected:
  // Called when the game starts or when spawned
  virtual void BeginPlay() override;
  virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
  virtual void Tick(float DeltaSeconds) override;
  bool ProcessConsoleCommand(const TArray<FString>& TextArgs, UWorld* World) override;

  UPROPERTY(EditAnywhere, BlueprintReadWrite)
  TObjectPtr<UEnhancedInputComponent> EnhancedInputComponent;

  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
  TObjectPtr<UInventoryComponent> Inventory;

  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Alchemy")
  TObjectPtr<UGloveFX> Gloves;

  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Alchemy")
  TObjectPtr<USnapBarrage> Barrage;

 private:
  struct FTrackedSnapHand
  {
    TWeakObjectPtr<UIsdkHandMeshComponent> Mesh;
    TUniquePtr<FFingerSnapGesture> Gesture;
  };

  TArray<FTrackedSnapHand> TrackedSnapHands;
  void LaunchSnap(const FTransform& Shot, bool bLeft, float PinDistance=0.f);
  TWeakObjectPtr<class ASnapFireball> RecentSnap;
  double PendingUntil = 0.;
  bool bPendingLeft = false;

  // Snap barrage: one snap per mark, or both hands within the window for all of them.
  struct FVolleyShot
  {
    TWeakObjectPtr<AActor> Actor;
    FVector LocalOffset;
    FVector From;
    float Delay = 0.f;
    bool bFinisher = false;
  };
  TArray<FVolleyShot> Volley;
  double VolleyUntil = 0.;
  bool bVolleyLeft = false;
  bool SnapAtMarks(const FVector& From, bool bLeft);
  class ASnapFireball* LaunchAtMark(const FBarrageMark& Mark, const FVector& From, bool bFinisher, float Volume);

  UPROPERTY(Transient)
  TArray<TObjectPtr<USoundBase>> FingerSnapSounds;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> ClapSound;

  bool bPalmsTogether = false;
  bool bWallReady = false;
  friend class FRingTest;
  float ComboTime = 0.f;
  float ComboHold = 0.f;
  using ECastPose = EAlchemyPose;
  struct FCastHand
  {
    bool Tracked = false;
    FVector Palm = FVector::ZeroVector, Index = FVector::ZeroVector, Middle = FVector::ZeroVector;
    FVector Knuckle = FVector::ZeroVector;
    ECastPose Pose = ECastPose::None;
  };
  // The sign a hand already holds gets looser limits, so a finger resting on a limit cannot flicker.
  static ECastPose ReadPose(const FVector4& Fingers, ECastPose Held = ECastPose::None);
  FSteadySign Signs[2];
  struct FPunchMotion
  {
    FVector Previous = FVector::ZeroVector;
    FVector Velocity = FVector::ZeroVector;
    FVector Travel = FVector::ZeroVector;
    bool bValid = false;
    void Sample(const FCastHand& Hand, FVector Origin, float Dt);
    FVector Into(FVector Normal) const;
  };
  FPunchMotion Punches[2];
  bool TryCounter(const FCastHand& Hand, const FPunchMotion& Motion, FVector View);
  friend class FWallPunchTest;
  friend class FWallGolemTest;
  void ProcessCasting(const FCastHand (&Hands)[2], float Dt);
  void InitCastRings();
  void ShowCombination(const FCastHand (&Hands)[2], FVector Eye, bool bCancel);
  bool ExecuteRecipe(const FAlchemyRecipe& Recipe, const FHitResult& Hit, FVector Eye, FVector Look);
  void EndCast();
  bool RaiseCover(const FHitResult& Hit, bool bWide);
  UPROPERTY(Transient)
  TArray<TObjectPtr<UStaticMeshComponent>> CastRings;
  UPROPERTY(Transient)
  TArray<TObjectPtr<UStaticMeshComponent>> CastLinks;
  UPROPERTY(Transient)
  TObjectPtr<class UTextRenderComponent> RecipeLabel;
  UPROPERTY(Transient)
  TObjectPtr<UStaticMeshComponent> TouchPreview;
  FAlchemyCombination Combination;
  FAlchemySurfaceReach SurfaceReach;
  const FAlchemyRecipe* DisplayedRecipe = nullptr;
  FVector PreviousPalmsCast[2] = {};
  bool bSampledPalm[2] = {};
  float CastTime = 0.f, RecipePulse = 0.f, ReachTime = 0.f;
  float PointHold[2] = {};
  bool bWaitPointRelease[2] = {};

  UPROPERTY(Transient)
  TObjectPtr<class UVRMannequin> Body;

  UPROPERTY(Transient)
  TArray<TObjectPtr<class UCapsuleComponent>> HitZones;

  void UpdateHitZones(const class UCameraComponent* View);
  void UpdateTraining(UCameraComponent* View, float DeltaSeconds);
  void PopulateArena(UCameraComponent* View, FName LevelName);
  friend class FTunnelWavesTest;
  enum class EWavePhase : uint8 { Off, Ready, Fighting, Break, Won, Lost };
  EWavePhase WavePhase = EWavePhase::Off;
  int32 WaveIndex = 0;
  float WaveDelay = 0.f;
  float RestartHold = 0.f;
  bool bRestartArmed = false;
  bool HasResult() const { return WavePhase==EWavePhase::Won || WavePhase==EWavePhase::Lost; }
  bool HasLiveEnemy() const;
  void UpdateWaves(UCameraComponent* View, float Dt);
  void UpdateRestart(const FCastHand (&Hands)[2], float Dt);
  void ClearWave();
  void RestartWaves();
  void RefreshHealth();
  float RespawnDelay = 0.f;
  float TrainingDelay = 1.f;
  UPROPERTY(Transient)
  TArray<TObjectPtr<class AFireSentry>> Sentries;
  UPROPERTY(Transient)
  TObjectPtr<class UTextRenderComponent> HealthLabel;

  // Debug only: PageUp/PageDown raise or lower the player, Home resets.
  void UpdateDebugHeight();
  float DebugHeightOffset = 0;
  float HeightLabelTime = 0.f;
  float NextHeightRepeat = .4f;
  UPROPERTY(Transient)
  TObjectPtr<class UTextRenderComponent> HeightLabel;

  // Inventory: index 0 is the left hand, 1 the right. Positions are world space.
  struct FInventoryHand
  {
    bool bTracked = false;
    bool bPinching = false;
    FVector Wrist = FVector::ZeroVector;
    FVector Palm = FVector::ZeroVector;
    FVector PalmNormal = FVector::ZeroVector;
    FVector Pinch = FVector::ZeroVector;
    FQuat Frame = FQuat::Identity;
    float PinchGap = 100.f;  // Index tip to thumb tip, centimetres.
    float SnapBlock = 0.f;   // Seconds left before this hand may snap again.
    TWeakObjectPtr<AInventoryItemActor> Held;
    int32 SourceSlot = INDEX_NONE;
    bool bFromQuickSlot = false;
    FTransform HeldOffset;
    FThrowTracker Throw;
  };

  void UpdateInventory(float DeltaSeconds);
  void StartPinch(int32 HandIndex);
  void EndPinch(int32 HandIndex);
  void HoldItem(int32 HandIndex, AInventoryItemActor* Item, bool bSnapToHand);
  bool IsInventoryBusy() const;
  bool IsHolding(int32 HandIndex) const;
  void LoadStarterInventory();
  void RefillSulfur(float DeltaSeconds);
  bool FindSulfurAim(const FVector& Eye, const FVector& Look, const FVector& From, FVector& Target) const;

  UPROPERTY(Transient)
  TObjectPtr<class UInventoryItemDefinition> Sulfur;

  float SulfurWait = 0.f;

  // Circles worn on the back of the left hand.
  FVector GetHandBack(float Lift) const;
  void UpdateCircleMark();
  void UpdatePalmThrust(class UInventoryItemDefinition* Circle);
  bool PayFor(const class UInventoryItemDefinition* Circle, const FVector& Where);
  AActor* SpawnCircleSummon(const class UInventoryItemDefinition* Circle, const FTransform& Where);

  UPROPERTY(Transient)
  TObjectPtr<UStaticMeshComponent> CircleMark;

  UPROPERTY(Transient)
  TObjectPtr<class UInventoryItemDefinition> CircleMarkItem;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> CircleEquipSound;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> ReachSealSound;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> CircleFizzleSound;

  FVector PreviousPalms[2];  // Relative to the actor, so walking does not read as a push.
  bool bPreviousPalmsValid = false;
  int32 ThrustFrames = 0;
  float ThrustWait = 0.f;
  float LastDeltaSeconds = 0.f;
  bool bUnequipPending = false;

  FInventoryHand InventoryHands[2];
  TArray<FVector> QuickSlotLocations;
  float PouchDwell = 0.f;
  float ClapQuiet = 0.f;  // Claps are ignored this long after inventory use.
  float LastLeftCurl = 2.f;
  bool bPouchOpen = false;
  friend class FSnapBarrageTest;

  UPROPERTY(Transient)
  TObjectPtr<AWristPouch> Pouch;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> PouchOpenSound;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> PouchStoreSound;

  void Walk(const FVector& Direction, float Speed, float DeltaSeconds);
  FGrabPull PullHands[2];
  UPROPERTY(Transient)
  TArray<TObjectPtr<UStaticMeshComponent>> GripRings;
  FFistWalk FistWalks[2];  // 0 left, 1 right. Only one walks at a time.
  bool bWalking = false;
};
