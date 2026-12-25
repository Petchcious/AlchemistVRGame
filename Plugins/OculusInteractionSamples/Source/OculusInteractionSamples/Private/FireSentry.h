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
  void StartVolley(float FirstShot, float Interval) { UntilShot = FirstShot; ShotInterval = Interval; }
  void GiveSpace() { if (!bCharging) UntilShot = FMath::Max(UntilShot, 4.5f); }
  void Rush();
  bool IsRushing() const { return RushTime > 0.f; }
  bool IsAirborne() const { return AirTime > 0.f; }
  void BraceForWave(float Seconds) { BraceTime = Seconds; }
  bool PopUp();
  enum class ELaunch { Fire, Wall, Floor, Punch, Drop, Golem };
  bool GetPinnedSnapPoint(FVector& Point) const;
  bool ReservePinnedSnap(FVector& Point,FVector& Outward);
  void KnockAway(FVector Direction, ELaunch Mode = ELaunch::Fire);
  void Ignite(UMaterialInterface* Fire);
  void PulseFirelight(FVector Contact, bool bIce, bool bFinal);
  void LaunchRagdoll(FVector Direction, ELaunch Mode = ELaunch::Fire);
  bool IsDefeated() const { return bDefeated; }
  bool IsImprisoned() const;
  class AStonePrison* GetPrison() const;
  virtual void Tick(float DeltaSeconds) override;

 private:
  friend class FWallPunchTest;
  friend class AStonePrison;
  void RefreshStacks();
  TWeakObjectPtr<AStonePrison> Prison;
  float StoneStop = 0.f;
  float SlamWindow = 0.f;
  TOptional<FHitResult> WallContact;
  FVector PinStart = FVector::ZeroVector;
  FVector PinNormal = FVector::ZeroVector;
  float PinTime = 0.f;
  bool bGolemPunch = false;
  double PinInset = 0.;
  void PinToWall(const FHitResult& Hit);
  void UpdatePin(float Dt);
  FVector StoneVelocity = FVector::ZeroVector;
  FVector FindSlamDirection(FVector Forward, double Speed) const;
  UFUNCTION()
  void OnStoneCollision(UPrimitiveComponent* Body, AActor* Other, UPrimitiveComponent* Surface,
                        FVector Impulse, const FHitResult& Hit);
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
  friend class FRingTest;
  bool AdvanceRush(FVector Aim, float Dt);
  float RushTime = 0.f, BraceTime = 0.f, AirTime = 0.f;
  double GroundZ = 0., Lift = 0.;
  static constexpr float HangTime = 1.65f;
  float MotionTime = 0.f;
  float BurnTime = 0.f;
  bool bDefeated = false;
  int32 Stacks = 0;
  UPROPERTY()
  TObjectPtr<class UTextRenderComponent> Meter;
  friend class FTunnelWavesTest;
  float ShotInterval = 6.f;
  float UntilShot = 7.f;
  float ShotOffset = 0.f;
  bool bCharging = false;
};
