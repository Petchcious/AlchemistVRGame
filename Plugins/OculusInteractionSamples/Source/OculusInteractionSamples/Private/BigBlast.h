#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/Actor.h"
#include "BigBlast.generated.h"

class UMaterialInstanceDynamic;
class APlayerCameraManager;
class UPointLightComponent;

// Short shake of the view only. The pawn, the hands and aiming stay where they are.
// In a headset the view shifts but never rotates, which would cause nausea.
UCLASS()
class UBlastShake : public UCameraModifier
{
  GENERATED_BODY()

 public:
  static constexpr float Seconds = .5f;
  static constexpr double MaxShift = 4.;  // Centimetres.

  void Start(float InStrength);
  virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;

 private:
  float Strength = 0.f;
  float Age = Seconds;
};

// The look of a big explosion, about six seconds long. Fire winds in, one dark impact frame, a white-out
// that shakes the camera, three blasts bursting out of each other, then the same fire climbs into a column
// and leaves curling smoke. The column is a swell, not a second hit: no flash, no shake. Damage and debris belong to the caller.
// Alchemy.BlastFlash and Alchemy.BlastShake scale what the player feels.
UCLASS(Transient, NotPlaceable)
class ABigBlast : public AActor
{
  GENERATED_BODY()

 public:
  static constexpr float DarkSeconds = .075f;
  static constexpr float WindUp = .2f;
  // Flashes closer together than this could trigger photosensitive players.
  static constexpr float MinGap = 1.1f;
  static constexpr float PillarAt = 1.75f;  // Fire starts to climb, seconds after the boom.
  static constexpr float FireSeconds = 4.f;
  static constexpr int32 SmokeBanks = 6;

  ABigBlast();
  // The white sphere starts after BoomDelay. Returns null right after a flash of another big blast.
  static ABigBlast* Raise(UWorld& World, const FVector& Center, bool bIce, float BoomDelay);
  virtual void Tick(float DeltaSeconds) override;

 private:
  void Start(bool bInIce, float BoomDelay);
  void Shake(APlayerCameraManager* Camera, float Strength);
  void RaiseSmoke(const FVector& Eye);

  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Smoke;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> SmokeMaterial;

  UPROPERTY()
  TObjectPtr<class USoundBase> ColumnSound;

  UPROPERTY()
  TObjectPtr<USoundBase> RoarSound;

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Blast;

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Veil;

  UPROPERTY()
  TObjectPtr<UPointLightComponent> Light;

  UPROPERTY(Transient)
  TObjectPtr<class UAudioComponent> ColumnRoar;

  UPROPERTY(Transient)
  TObjectPtr<UMaterialInstanceDynamic> VeilLook;

  float Boom = 0.f;
  float Age = 0.f;
  float FloorZ = 0.f;
  bool bIce = false;
  bool bBoomed = false;
  bool bSmoked = false;
  bool bHushed = false;
  bool bReplaced = false;
};
