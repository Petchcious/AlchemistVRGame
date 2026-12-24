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
  static bool CastForest(AActor& Caster, const FHitResult& Ground, FVector Eye, FVector Look);
  static AWallSpike* CastFrom(AActor& Caster, const FHitResult& Surface, FVector Eye, FVector Look, bool bPrison=false);
  virtual void Tick(float DeltaSeconds) override;
  void Shatter(const FHitResult& Hit, bool bSnapBlast = false);
  // True from the moment the stones block until they shatter.
  bool IsSolid() const;
  // Centre line of the main stone. False until it is solid.
  bool GetAxis(FVector& OutRoot, FVector& OutTip) const;

 private:
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Crest;
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Trail;
  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Bolts;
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
  float PillarPitch = 60.f;
  TWeakObjectPtr<class APillarBurst> RiseFX;
  int32 RiseBeats = 0;
  float Age = 0.f;
  float Reach = 0.f;
  float Extended = 0.f;
  bool bStruck = false;
  TWeakObjectPtr<AWallSpike> NextInRow;
  bool bIntermediate = false;
  TWeakObjectPtr<class AFireSentry> PrisonTarget;
  bool bCaptureWave = false;
  bool bForest = false;
  UPROPERTY()
  TObjectPtr<class UStaticMesh> Thorn;
  void IgniteNeighbors(FVector Impact);
  float ChainDelay = 0.f;
  FVector ChainPoint = FVector::ZeroVector;
  FVector ChainNormal = FVector::UpVector;
};
