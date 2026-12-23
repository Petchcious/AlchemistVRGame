#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaterLeak.generated.h"

// Water dripping from the ceiling into a puddle. A glove that touches either gets wet.
UCLASS()
class AWaterLeak : public AActor
{
  GENERATED_BODY()

 public:
  AWaterLeak();
  virtual void BeginPlay() override;

  bool IsInWater(const FVector& Point) const;
  static bool TouchesAny(UWorld& World, TConstArrayView<FVector> Points);

  UPROPERTY(EditAnywhere, Category="Water", meta=(ClampMin="50"))
  float Height = 600.f;

  UPROPERTY(EditAnywhere, Category="Water", meta=(ClampMin="10"))
  float PuddleRadius = 60.f;

 private:
  virtual void OnConstruction(const FTransform& Transform) override;
  void Layout();

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Puddle;

  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Streams;

  UPROPERTY()
  TObjectPtr<class UAudioComponent> Drips;
};
