#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "WallSpike.generated.h"

UCLASS(Transient)
class USpikeBlast : public UActorComponent
{
  GENERATED_BODY()
 public:
  USpikeBlast();
  void Start(FVector Impact);
  virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
 private:
  struct FShard
  {
    TWeakObjectPtr<UStaticMeshComponent> Mesh;
    FVector Previous;
    float Radius;
  };
  TArray<FShard> Flying;
};

UCLASS(Transient, NotPlaceable)
class AWallSpike : public AActor
{
  GENERATED_BODY()
 public:
  AWallSpike();
  static AWallSpike* CastFrom(AActor& Caster, const FHitResult& Surface, FVector Eye, FVector Look);
  virtual void Tick(float DeltaSeconds) override;
  void Shatter(const FHitResult& Hit, bool bSnapBlast = false);

 private:
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Crest;
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Trail;
  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Spikes;
  UPROPERTY()
  TObjectPtr<class USoundBase> Rise;
  UPROPERTY()
  TObjectPtr<class UMaterialInstanceDynamic> CrestFX;
  TArray<FVector> Path;
  FVector Normal;
  FVector Strike;
  float Travel = 0.f;
  float Age = 0.f;
  float Reach = 0.f;
  float Extended = 0.f;
  bool bStruck = false;
  TWeakObjectPtr<AWallSpike> NextInRow;
  bool bIntermediate = false;
  void IgniteNeighbors(FVector Impact);
  float ChainDelay = 0.f;
  FVector ChainPoint = FVector::ZeroVector;
  FVector ChainNormal = FVector::UpVector;
};
