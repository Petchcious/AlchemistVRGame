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
  static constexpr int32 MaxStacks = 4;
  int32 GetStacks() const { return Stacks; }
  bool RegisterSnap(bool bPaired = false);
  void Stagger(int32 Index) { ShotOffset = Index * 2.f; UntilShot += ShotOffset; }
  enum class ELaunch { Fire, Wall, Floor };
  void KnockAway(FVector Direction, ELaunch Mode = ELaunch::Fire);
  void Ignite(UMaterialInterface* Fire);
  void PulseFirelight(FVector Contact, bool bIce, bool bFinal);
  void LaunchRagdoll(FVector Direction, ELaunch Mode = ELaunch::Fire);
  bool IsDefeated() const { return bDefeated; }
  virtual void Tick(float DeltaSeconds) override;

 private:
  void Sizzle(class USceneComponent* Parent, FName Bone, float Seconds);
  UPROPERTY()
  TObjectPtr<class USoundBase> SizzleSound;
  UPROPERTY()
  TObjectPtr<class UAudioComponent> SizzleAudio;
  UPROPERTY()
  TObjectPtr<class UPointLightComponent> Firelight;
  float LightTime = 0.f;
  float LightPeak = 0.f;
  UPROPERTY()
  TObjectPtr<class UVRMannequin> Manny;
  UPROPERTY()
  TObjectPtr<class UCapsuleComponent> Target;
  UPROPERTY()
  TObjectPtr<class USkeletalMeshComponent> Ragdoll;
  UPROPERTY()
  TArray<TObjectPtr<class UMaterialBillboardComponent>> Flames;
  float MotionTime = 0.f;
  float BurnTime = 0.f;
  bool bDefeated = false;
  int32 Stacks = 0;
  UPROPERTY()
  TObjectPtr<class UTextRenderComponent> Meter;
  float UntilShot = 7.f;
  float ShotOffset = 0.f;
  bool bCharging = false;
};
