#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AlchemyBreak.generated.h"

// The destroy ring's touch: a flash, plus cracks and chips where the surface itself survives.
UCLASS(Transient, NotPlaceable)
class AAlchemyBreak : public AActor
{
  GENERATED_BODY()

 public:
  AAlchemyBreak();
  // Shatters player-made stone. Anything else is scenery and only gets the effect for now.
  static AAlchemyBreak* Break(AActor& Caster, const FHitResult& Hit);
  virtual void Tick(float DeltaSeconds) override;

 private:
  void MarkSurface(const FHitResult& Hit);

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Flash;

  UPROPERTY()
  TObjectPtr<USceneComponent> Cracks;

  UPROPERTY()
  TObjectPtr<UStaticMesh> CrackMesh;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> CrackBase;

  UPROPERTY()
  TObjectPtr<class USoundBase> Sound;

  UPROPERTY()
  TObjectPtr<class USoundAttenuation> Attenuation;

  UPROPERTY(Transient)
  TObjectPtr<class UMaterialInstanceDynamic> FlashFX;

  float Age = 0.f;
};
