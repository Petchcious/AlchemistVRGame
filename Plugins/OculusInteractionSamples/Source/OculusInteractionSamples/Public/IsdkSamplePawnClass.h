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

#include "IsdkSamplePawnClass.generated.h"

class UEnhancedInputComponent;
class UIsdkHandMeshComponent;
class USoundBase;
struct FFingerSnapGesture;
class AInventoryItemActor;
class AWristPouch;
class UInventoryComponent;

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
  virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* ControllerInstigator, AActor* Causer) override;

  // World-space palms and their matching fingertip samples, one entry per tracked hand.
  UFUNCTION(BlueprintCallable, Category="Alchemy")
  void UpdateAlchemyHands(const TArray<FVector>& Palms, const TArray<FVector>& IndexTips,
                          const TArray<FVector>& MiddleTips);

  UFUNCTION(BlueprintCallable, Category="Alchemy")
  void UpdateLeftGrip(FVector WristWorld, float CurlDistance, float DeltaSeconds);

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

 private:
  struct FTrackedSnapHand
  {
    TWeakObjectPtr<UIsdkHandMeshComponent> Mesh;
    TUniquePtr<FFingerSnapGesture> Gesture;
  };

  TArray<FTrackedSnapHand> TrackedSnapHands;

  UPROPERTY(Transient)
  TArray<TObjectPtr<USoundBase>> FingerSnapSounds;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> ClapSound;

  bool bPalmsTogether = false;
  bool bWallReady = false;

  UPROPERTY(Transient)
  TObjectPtr<class UVRMannequin> Body;

  UPROPERTY(Transient)
  TArray<TObjectPtr<class UCapsuleComponent>> HitZones;

  void UpdateHitZones(const class UCameraComponent* View);
  void UpdateTraining(UCameraComponent* View, float DeltaSeconds);
  void RefreshHealth();
  float RespawnDelay = 0.f;
  float TrainingDelay = 1.f;
  UPROPERTY(Transient)
  TObjectPtr<class AFireSentry> Sentry;
  UPROPERTY(Transient)
  TObjectPtr<class UTextRenderComponent> HealthLabel;

  UPROPERTY(Transient)
  TObjectPtr<UStaticMeshComponent> GripCircle;

  UPROPERTY(Transient)
  TObjectPtr<class UMaterialInstanceDynamic> GripMaterial;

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
  };

  void UpdateInventory(float DeltaSeconds);
  void StartPinch(int32 HandIndex);
  void EndPinch(int32 HandIndex);
  void HoldItem(int32 HandIndex, AInventoryItemActor* Item, bool bSnapToHand);
  bool IsInventoryBusy() const;
  bool IsHolding(int32 HandIndex) const;
  void LoadStarterInventory();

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

  UPROPERTY(Transient)
  TObjectPtr<AWristPouch> Pouch;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> PouchOpenSound;

  UPROPERTY(Transient)
  TObjectPtr<USoundBase> PouchStoreSound;

  FVector GripOrigin = FVector::ZeroVector;
  float GripYaw = 0;  // Facing when the grip started; walk directions snap to it.
  float GripTime = 0;
  bool bWalking = false;
};
