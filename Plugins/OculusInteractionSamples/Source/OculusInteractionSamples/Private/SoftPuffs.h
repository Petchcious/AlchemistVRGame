#pragma once

#include "CoreMinimal.h"
#include "SoftPuffs.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// A fixed set of soft camera-facing planes for smoke, steam and plaster dust.
USTRUCT()
struct FSoftPuffs
{
  GENERATED_BODY()

  struct FPuff
  {
    FVector Location = FVector::ZeroVector;
    FVector Velocity = FVector::ZeroVector;
    float Age = 0.f, Life = 0.f, StartSize = 0.f, EndSize = 0.f, Opacity = 0.f;
  };

  void Init(AActor& Owner, UStaticMesh* Plane, UMaterialInterface* Material, int32 Count);
  // Reuses the oldest puff when all are in use.
  void Emit(const FPuff& Puff, const FLinearColor& Color);
  void Update(float DeltaSeconds, const FVector& Eye);
  int32 CountActive() const;

 private:
  UPROPERTY(Transient)
  TArray<TObjectPtr<UStaticMeshComponent>> Planes;

  UPROPERTY(Transient)
  TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;

  TArray<FPuff> Puffs;
};
