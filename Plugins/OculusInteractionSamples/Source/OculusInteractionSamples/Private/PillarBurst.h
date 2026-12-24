#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoftPuffs.h"
#include "PillarBurst.generated.h"

// One temporary effect per group so the dust can linger after a snap shatters it.
UCLASS(Transient, NotPlaceable)
class APillarBurst : public AActor
{
  GENERATED_BODY()
 public:
  APillarBurst();
  void WallSlam(float Strength);
  void Impact(FVector Point, FVector Direction, float Strength, bool bEnemy);
  void Emit(FVector Foot, float HalfWidth, int32 Beat, bool bFinal);
  virtual void Tick(float DeltaSeconds) override;
  int32 CountDust() const { return Dust.CountActive(); }
  bool HasAudio() const { return Crunch && Attenuation; }

 private:
  UPROPERTY()
  FSoftPuffs Dust;
  UPROPERTY()
  TObjectPtr<UStaticMesh> Plane;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> Haze;
  UPROPERTY()
  TObjectPtr<class USoundBase> Crunch;
  UPROPERTY()
  TObjectPtr<class USoundAttenuation> Attenuation;
};
