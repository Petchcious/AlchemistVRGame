#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoftPuffs.h"
#include "GroundFire.generated.h"

class UPointLightComponent;

// A normal snap hit on a body: flames shoot up from the floor around it, light the ground,
// tear into thin streaks and leave a ring of smoke. Smaller than the finisher.
UCLASS(Transient, NotPlaceable)
class AGroundFire : public AActor
{
  GENERATED_BODY()

 public:
  static constexpr float BurnSeconds = 1.5f;

  AGroundFire();
  // Feet is used where no floor lies below. A new fire replaces one still burning at the same spot.
  static AGroundFire* Raise(UWorld& World, const FVector& Body, const FVector& Feet, float Power, bool bIce);
  virtual void Tick(float DeltaSeconds) override;

 private:
  void Start(float InPower, bool bInIce);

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

  float Power = 1.f;
  float Age = 0.f;
  bool bSmoked = false;
};
