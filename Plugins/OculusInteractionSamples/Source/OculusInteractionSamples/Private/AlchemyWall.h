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
  void AbsorbShot(AActor* Shooter);
  void DisableCounter() { bAcceptsCharge=false; }
  bool CanCounter(const AActor* Player) const;
  FVector CounterTarget() const;
  void Shatter(const FHitResult& Hit, FVector PunchVelocity = FVector::ZeroVector);
  static AActor* CreateDebris(UWorld& World, FVector Impact);
  static void ThrowFragment(AActor& Debris, const FHitResult& Hit, FQuat Rotation,
                            FVector Position, FVector Cell, bool bHeavy, FVector PunchVelocity = FVector::ZeroVector);
  void MarkPlatform() { bPlatform = true; }
  bool IsPlatform() const { return bPlatform; }

 private:
  friend class AAlchemyBreak;
  TWeakObjectPtr<class AAlchemyBreak> PendingPunch;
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

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> CounterRing;
  TWeakObjectPtr<AActor> Attacker;
  double CounterUntil = 0.;
  float Age = 0.0f;
  bool bPlatform = false;
  bool bAcceptsCharge = true;
};
