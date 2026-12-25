#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnapBarrage.h"
#include "SnapFireball.generated.h"

class UMaterialInstanceDynamic;

UCLASS(Transient, NotPlaceable)
class ABlastCloud : public AActor
{
  GENERATED_BODY()
 public:
  ABlastCloud();
  void Init(float Diameter, bool bIce);
  // Leaves a scorch on stable ground below Origin.
  static void MarkFloor(UWorld& World, const FVector& Origin, float Diameter, bool bIce);
  virtual void Tick(float DeltaSeconds) override;
 private:
  void FaceView();
  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Cloud;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> Scorch;
  UPROPERTY()
  TObjectPtr<USoundBase> Smoulder;
};

UCLASS(Transient, NotPlaceable)
class ASnapFireball : public AActor
{
  GENERATED_BODY()

 public:
  ASnapFireball();
  void EnableSnapArc(bool bDouble = false) { bSnapArc = true; bPaired = bDouble; }
  bool JoinSnap(FVector OtherHand);
  void ExtendToPin(float Distance)
  {
    ExtraFlightTime=FMath::Max(0.f,Distance/GetFlightSpeed()-GetFlightDuration());
  }
  // Follows a barrage mark. Call before BeginPlay. Volume below 1 keeps volleys from clipping.
  void LockOn(const FBarrageMark& Mark, FVector From, float InVolume = 1.f);
  bool IsHostile() const { return bHostile; }
  void SetHostile() { bHostile = true; }
  static void Charge(AActor& Source);
  static void PlayExplosion(AActor& Source, const FHitResult& Hit, const ASnapFireball* Shot = nullptr);
  // Sets off loose sulfur around Point, nearest first. Returns false when there is none.
  static bool DetonateSulfur(AActor& Source, const FVector& Point, float Radius, float Delay = 0.f);
  virtual void BeginPlay() override;
  virtual void EndPlay(const EEndPlayReason::Type Reason) override;
  virtual void Tick(float DeltaSeconds) override;
  // Call before BeginPlay (deferred spawn). 1 is the finger-snap fireball.
  void SetPower(float InPower) { Power = FMath::Max(0.1f, InPower); }

 private:
  void SpawnCloud(FVector Center, float Diameter);
  // bDrawn: an ABigBlast already shows the fire.
  void Erupt(FVector Center, bool bFinisher, bool bDrawn = false);
  void SpawnWave(FVector Center);
  void SetFlame(bool bBlue);
  void SulfurStep(int32 Step);
  bool bSulfur = false;
  bool bGiant = false;
  float SulfurDelay = 0.f;
  float SulfurAge = 0.f;
  int32 SulfurSteps = 0;
  void ImpactFrame(FVector Center, float Size, bool bNova = false);
  UPROPERTY()
  TObjectPtr<UMaterialInterface> NovaMaterial;
  float FinishDelay = 0.f;
  // Holds the shot at Center while the fire winds in. The eruption follows in Tick.
  void BeginFinish(FVector Center, FVector Front);
  bool bBigBlast = false;
  void FollowMark();
  FBarrageMark Lock;
  float Volume = 1.f;
  TWeakObjectPtr<class AFireSentry> FinisherTarget;
  FVector WallRelease=FVector::ZeroVector;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> ImpactMaterial;
  void UpdateArc();
  // The bolts outlive the shot, so its last light still shows after a hit.
  TWeakObjectPtr<class ASnapBolt> Bolt;
  TWeakObjectPtr<class ASnapBolt> SecondBolt;
  FVector SecondOrigin = FVector::ZeroVector;
  FVector JoinPoint = FVector::ZeroVector;
  FVector AimPoint = FVector::ZeroVector;
  float JoinStart = 0.f;
  float JoinEnd = 0.f;
  float ExtraFlightTime = 0.f;
  bool bSnapArc = false;
  bool bPaired = false;
  bool bHostile = false;
  FLinearColor ArcData = FLinearColor::Black;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> BlueFire;
  UPROPERTY()
  TObjectPtr<UStaticMesh> Plane;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> Fire;

  UPROPERTY()
  TArray<TObjectPtr<USoundBase>> BlastSounds;
  UPROPERTY()
  TObjectPtr<USoundBase> EruptSound;
  UPROPERTY()
  TObjectPtr<USoundBase> FinisherSound;
  UPROPERTY()
  TObjectPtr<USoundBase> PillarSound;
  UPROPERTY()
  TObjectPtr<USoundBase> WhooshSound;
  UPROPERTY()
  TObjectPtr<USoundBase> RoarSound;
  UPROPERTY()
  TObjectPtr<USoundBase> ChargeSound;
  UPROPERTY()
  TObjectPtr<UMaterialInterface> Pillar;

  float GetFlightDuration() const;
  float GetFlightSpeed() const;

  float FlightTime = 0.0f;
  float Power = 1.0f;
};
