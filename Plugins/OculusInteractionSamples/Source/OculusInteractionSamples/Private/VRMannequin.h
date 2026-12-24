#pragma once

#include "Components/PoseableMeshComponent.h"
#include "VRMannequin.generated.h"

UCLASS(Transient)
class UVRMannequin : public UPoseableMeshComponent
{
  GENERATED_BODY()

 public:
  void UpdateSentry(float Time, float Pain, bool bCasting, bool bRunning);
  void UpdateBody(const FTransform& View, const TOptional<FVector>& Left,
                  const TOptional<FVector>& Right, float DeltaSeconds);
  // Debug height changes must rescale the body instead of reading as a crouch.
  void ShiftStandingHeight(float Delta) { StandingHeight += Delta; }
  float GetHeading() const { return Heading; }
  float GetStandingHeight() const { return StandingHeight; }

 private:
  void SolveLimb(FName Upper, FName Lower, FName End, FVector Target, FVector Pole, bool bArm);

  TArray<FTransform> Reference;
  FVector PreviousEye = FVector::ZeroVector;
  float Heading = 0;
  float Phase = 0;
  float Stride = 0;
  float StandingHeight = 168;
  bool bInitialized = false;
};
