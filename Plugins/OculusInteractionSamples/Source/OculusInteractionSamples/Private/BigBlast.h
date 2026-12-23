#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/Actor.h"
#include "BigBlast.generated.h"

class UMaterialInstanceDynamic;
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

// The look of a big explosion: fire winds in, one dark impact frame, then a white sphere that
// washes out the view and shakes the camera. Damage, sound and debris belong to the caller.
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

  ABigBlast();
  // The white sphere starts after BoomDelay. Returns null while another big blast is still fresh.
  static ABigBlast* Raise(UWorld& World, const FVector& Center, bool bIce, float BoomDelay);
  virtual void Tick(float DeltaSeconds) override;

 private:
  void Start(bool bIce, float BoomDelay);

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
  bool bBoomed = false;
};
