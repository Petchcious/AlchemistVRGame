#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FireSentry.generated.h"

UCLASS(Transient, NotPlaceable)
class AFireSentry : public AActor
{
  GENERATED_BODY()
 public:
  AFireSentry();
  virtual void Tick(float DeltaSeconds) override;

 private:
  float UntilShot = 7.f;
  bool bCharging = false;
};
