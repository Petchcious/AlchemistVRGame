#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FinisherWave.generated.h"

UCLASS(Transient, NotPlaceable)
class AFinisherWave : public AActor
{
  GENERATED_BODY()
 public:
  AFinisherWave();
  void Start(bool bIce, bool bFromEarth=false);
  virtual void Tick(float DeltaSeconds) override;

 private:
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Ring;
  UPROPERTY()
  TObjectPtr<UStaticMesh> Stone;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> RockMaterial;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> DustMaterial;
  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Dust;
  float Age = 0.f;
  bool bEarthquake = false;
};
