#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AlchemyWall.generated.h"

UCLASS(Transient, NotPlaceable)
class AAlchemyWall : public AActor
{
  GENERATED_BODY()

 public:
  AAlchemyWall();
  static FQuat PlacementRotation(const FVector& Normal, const FQuat& View);
  static FVector ClearPlayer(const FTransform& Placement, FVector Eye, FVector Torso);
  static bool SweepWalk(UWorld& World, FVector Start, FVector End, float HalfHeight,
                        FCollisionQueryParams Query, FHitResult& Hit);
  virtual void BeginPlay() override;
  virtual void Tick(float DeltaSeconds) override;
  bool IsFullyRaised() const { return Age >= GrowthDuration; }
  void Shatter(const FHitResult& Hit);
  static AActor* CreateDebris(UWorld& World, FVector Impact);
  static void ThrowFragment(AActor& Debris, const FHitResult& Hit, FQuat Rotation,
                            FVector Position, FVector Cell, bool bHeavy);
  void MarkPlatform() { bPlatform = true; }
  bool IsPlatform() const { return bPlatform; }

 private:
  void PlayRiseEffects();
  static constexpr float GrowthDuration = 0.38f;

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> ArcPlane;

  UPROPERTY(Transient)
  TObjectPtr<class UMaterialInstanceDynamic> ArcMaterial;

  UPROPERTY()
  TObjectPtr<class USoundBase> RiseSound;

  UPROPERTY()
  TObjectPtr<class USoundAttenuation> RiseAttenuation;

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Stone;

  float Age = 0.0f;
  bool bPlatform = false;
};
