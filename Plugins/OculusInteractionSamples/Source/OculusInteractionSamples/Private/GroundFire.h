#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoftPuffs.h"
#include "GroundFire.generated.h"

class UPointLightComponent;

// A normal snap hit: a drawn blast bursts from the floor, billows, keeps breaking open while it cools
// and leaves a ring of smoke. Six looks, never the same one twice in a row. Smaller than the finisher.
UCLASS(Transient, NotPlaceable)
class AGroundFire : public AActor
{
  GENERATED_BODY()

 public:
  static constexpr float BurnSeconds = 3.f;
  static constexpr int32 Looks = 6;

  AGroundFire();
  // Feet is used where no floor lies below. A new fire replaces one still burning at the same spot.
  static AGroundFire* Raise(UWorld& World, const FVector& Body, const FVector& Feet, float Power, bool bIce);
  virtual void Tick(float DeltaSeconds) override;
  int32 GetLook() const { return Look; }

 private:
  void Start(float InPower, bool bInIce, float InHeap);

  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Flames;

  UPROPERTY()
  TObjectPtr<UPointLightComponent> Glow;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> SmokeMaterial;

  UPROPERTY()
  TObjectPtr<class USoundBase> RoarSound;

  UPROPERTY(Transient)
  FSoftPuffs Smoke;

  int32 Look = 0;
  float Heap = 0.f;  // How much fire of earlier hits glows behind this one.
  float Power = 1.f;
  float Age = 0.f;
  bool bSmoked = false;
};
