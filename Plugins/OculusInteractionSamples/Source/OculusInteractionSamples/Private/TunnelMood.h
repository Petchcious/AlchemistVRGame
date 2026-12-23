#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoftPuffs.h"
#include "TunnelMood.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;

// Keeps the tunnel quiet until something big explodes: then lanterns sway and flicker,
// plaster falls from the vault and the fire roars through. One per level.
UCLASS()
class ATunnelMood : public AActor
{
  GENERATED_BODY()

 public:
  ATunnelMood();
  virtual void BeginPlay() override;
  virtual void Tick(float DeltaSeconds) override;

  // Does nothing in levels without a tunnel mood.
  static void Shake(UWorld& World, const FVector& Center, float Strength);

  UFUNCTION(BlueprintPure, Category="Tunnel")
  int32 CountShakingLamps() const;
  UFUNCTION(BlueprintPure, Category="Tunnel")
  int32 CountDust() const { return Dust.CountActive(); }

 private:
  struct FLamp
  {
    TWeakObjectPtr<UPointLightComponent> Light;
    TWeakObjectPtr<UMaterialInstanceDynamic> Glow;
    FVector Home = FVector::ZeroVector;
    float Intensity = 0.f;
    float Shake = 0.f;
    float Phase = 0.f;
  };

  void React(const FVector& Center, float Strength);
  bool FindVault(FVector& Point) const;
  void DropChips();

  TArray<FLamp> Lamps;
  FVector Epicenter = FVector::ZeroVector;
  float Shedding = 0.f;
  float NextDust = 0.f;
  float Calm = 0.f;

  UPROPERTY(Transient)
  FSoftPuffs Dust;

  UPROPERTY(Transient)
  TArray<TObjectPtr<UMaterialInstanceDynamic>> Glows;

  UPROPERTY()
  TObjectPtr<class UAudioComponent> Ambience;

  UPROPERTY()
  TObjectPtr<class USoundBase> Roar;

  UPROPERTY()
  TObjectPtr<UStaticMesh> Plane;

  UPROPERTY()
  TObjectPtr<UStaticMesh> Chip;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> DustMaterial;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> ChipMaterial;
};
