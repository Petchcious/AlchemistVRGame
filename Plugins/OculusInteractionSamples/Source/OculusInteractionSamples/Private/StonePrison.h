#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StonePrison.generated.h"

class AFireSentry;

UCLASS(Transient, NotPlaceable)
class AStonePrison : public AActor
{
  GENERATED_BODY()
 public:
  AStonePrison();
  static AStonePrison* Capture(AActor& Caster, AFireSentry& Enemy, FVector Base);
  void Shatter(const FHitResult& Hit, FVector Punch = FVector::ZeroVector);
  virtual void Tick(float Dt) override;
 private:
  TWeakObjectPtr<AFireSentry> Captive;
  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Stones;
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Seal;
  float Age = 0.f;
};
