#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AlchemyRecipe.h"
#include "StoneTechnique.generated.h"

// Short-lived stone strikes. Persistent prisons retain their own collision and lifetime.
UCLASS(Transient, NotPlaceable)
class AStoneTechnique : public AActor
{
  GENERATED_BODY()
public:
  AStoneTechnique();
  static bool CastAt(AActor& Caster, const FAlchemyRecipe& Recipe, const FHitResult& Ground, FVector Eye, FVector Look);
  virtual void Tick(float Dt) override;
  bool HasAudio() const { return Rise && Slam && Seal; }
private:
  UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
  UPROPERTY() TObjectPtr<UStaticMesh> Block;
  UPROPERTY() TObjectPtr<UStaticMesh> Tip;
  UPROPERTY() TObjectPtr<UMaterialInterface> Rock;
  UPROPERTY() TObjectPtr<class USoundBase> Rise;
  UPROPERTY() TObjectPtr<USoundBase> Slam;
  UPROPERTY() TObjectPtr<USoundBase> Seal;
  UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
  EAlchemyRecipe Spell=EAlchemyRecipe::None;
  float Age=0.f;
  TArray<FVector> Rest;
  double Range=0.;
  double WallDepth=0.;
  FVector TouchLocal=FVector::ZeroVector;
  FVector SocketLocal=FVector::ZeroVector;
  bool bHit=false;
  void Build(const FAlchemyRecipe& Recipe);
  void Strike(double From, double To);
};
