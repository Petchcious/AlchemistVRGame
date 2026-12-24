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
// that shakes the camera, three blasts bursting out of each other, a whirl that falls into a dome,
// a second dark frame, a pillar of fire, and curling smoke. Damage and debris belong to the caller.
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
  static constexpr float PillarAt = 2.15f;  // After the boom.
  static constexpr float FireSeconds = 3.f;
  static constexpr int32 SmokeBanks = 6;

  ABigBlast();
  // The white sphere starts after BoomDelay. Returns null right after a flash of another big blast.
  static ABigBlast* Raise(UWorld& World, const FVector& Center, bool bIce, float BoomDelay);
  virtual void Tick(float DeltaSeconds) override;

 private:
  void Start(bool bInIce, float BoomDelay);
  // Another blast flashes soon: skip this one's second dark frame, glow and shake.
  void Calm();
  void Shake(APlayerCameraManager* Camera, float Strength);
  void RaiseSmoke(const FVector& Eye);

  UPROPERTY()
  TArray<TObjectPtr<UStaticMeshComponent>> Smoke;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> SmokeMaterial;

  UPROPERTY()
  TObjectPtr<class USoundBase> PillarSound;

  UPROPERTY()
  TObjectPtr<USoundBase> RoarSound;

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Blast;

  UPROPERTY()
  TObjectPtr<UStaticMeshComponent> Veil;

  UPROPERTY()
  TObjectPtr<UPointLightComponent> Light;

  UPROPERTY(Transient)
  TObjectPtr<UMaterialInstanceDynamic> VeilLook;

  float Boom = 0.f;
  float Age = 0.f;
  float FloorZ = 0.f;
  bool bIce = false;
  bool bBoomed = false;
  bool bPillar = false;
  bool bSmoked = false;
  bool bCalm = false;
  bool bReplaced = false;
};
