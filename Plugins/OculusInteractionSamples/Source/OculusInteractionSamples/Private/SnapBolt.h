#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnapBolt.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// The broken fire bolt of a snap, a jagged line that flies from the fingers to the target.
// It lights up three times and is dark in between. The material holds that timing (import_snap_bolt.py).
UCLASS(Transient, NotPlaceable)
class ASnapBolt : public AActor
{
  GENERATED_BODY()
 public:
  ASnapBolt();
  // Starts at From. A bolt that carries on from Before keeps its clock.
  static ASnapBolt* Strike(UWorld& World, FVector From, bool bIce, float Seed, const ASnapBolt* Before = nullptr);
  // Draws one out of sight, so the first snap does not wait for its shaders.
  static void Warm(UWorld& World, FVector Around);
  // Call while the shot flies.
  void Reach(FVector InTip) { Tip = InTip; }
  // The shot is gone. What is left of the bolt burns out by itself.
  void Land();
  virtual void Tick(float DeltaSeconds) override;
 private:
  void Face();
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Line;
  UPROPERTY()
  TObjectPtr<UMaterialInstanceDynamic> LineLook;
  FVector Tip = FVector::ZeroVector;
  float Born = 0.f;
  bool bLanded = false;
};
