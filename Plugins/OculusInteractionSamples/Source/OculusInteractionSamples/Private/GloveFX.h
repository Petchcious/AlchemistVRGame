#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SoftPuffs.h"
#include "GloveFX.generated.h"

class UMaterialInstanceDynamic;

// Shows the state of the ignition gloves on the gloves: hot after repeated snaps,
// wet and unable to spark after touching water. Hand 0 is left, 1 is right.
UCLASS()
class UGloveFX : public UActorComponent
{
  GENERATED_BODY()

 public:
  static constexpr float WetSeconds = 3.5f;

  UGloveFX();
  void Bind(int32 Hand, UMaterialInstanceDynamic* Look);

  UFUNCTION(BlueprintCallable, Category="Gloves")
  void UpdateHand(int32 Hand, bool bTracked, FVector Palm, FVector IndexTip, FVector MiddleTip, float DeltaSeconds);
  void UpdatePuffs(float DeltaSeconds, const FVector& Eye) { Puffs.Update(DeltaSeconds, Eye); }
  void DissolveRing(const FVector& Palm, const FVector& Eye);

  // Returns false when the glove is too wet to spark; only a click comes out then.
  bool Snap(int32 Hand, const FVector& Where);

  UFUNCTION(BlueprintPure, Category="Gloves")
  float GetHeat(int32 Hand) const { return Hands[Hand & 1].Heat; }
  UFUNCTION(BlueprintPure, Category="Gloves")
  float GetWet(int32 Hand) const { return Hands[Hand & 1].Wet; }
  int32 CountPuffs() const { return Puffs.CountActive(); }

 private:
  struct FHand
  {
    float Heat = 0.f;
    float Wet = 0.f;  // Seconds until dry.
    float NextPuff = 0.f;
    bool bInWater = false;
    bool bHasLast = false;
    FVector Last = FVector::ZeroVector;
  };

  void Steam(const FVector& Where, int32 Count, float Size);

  FHand Hands[2];

  UPROPERTY(Transient)
  TObjectPtr<UMaterialInstanceDynamic> Looks[2];

  UPROPERTY(Transient)
  FSoftPuffs Puffs;

  UPROPERTY()
  TObjectPtr<UStaticMesh> Plane;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> PuffMaterial;

  UPROPERTY()
  TObjectPtr<class USoundBase> Sizzle;

  UPROPERTY()
  TObjectPtr<class USoundBase> DeadSpark;
};
