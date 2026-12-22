#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnapFireball.generated.h"

UCLASS(Transient, NotPlaceable)
class ASnapFireball : public AActor
{
  GENERATED_BODY()

 public:
  ASnapFireball();
  void EnableSnapArc() { bSnapArc = true; }
  void SetHostile() { bHostile = true; }
  static void Charge(AActor& Source);
  virtual void BeginPlay() override;
  virtual void Tick(float DeltaSeconds) override;
  // Call before BeginPlay (deferred spawn). 1 is the finger-snap fireball.
  void SetPower(float InPower) { Power = FMath::Max(0.1f, InPower); }

 private:
  void Explode(const FHitResult& Hit);
  void DetonatePlatform(FVector Center);
  void UpdateArc();
  bool bSnapArc = false;
  bool bHostile = false;
  FLinearColor ArcData = FLinearColor::Black;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> BlueFire;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> Arc;
  UPROPERTY()
  TObjectPtr<UStaticMesh> Plane;
  UPROPERTY()
  TObjectPtr<UMaterialInstanceDynamic> ArcInstance;
  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Ribbons;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> Fire;

  UPROPERTY()
  TObjectPtr<USoundBase> ImpactSound;
  UPROPERTY()
  TObjectPtr<USoundBase> PlatformBoom;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> Pillar;

  float GetFlightDuration() const;
  float GetFlightSpeed() const;

  float FlightTime = 0.0f;
  float Power = 1.0f;
};
