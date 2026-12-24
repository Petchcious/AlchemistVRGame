#pragma once

#include "CoreMinimal.h"

// Bit 0 = left, bit 1 = right. Only locomotion consumes this mask.
inline bool AllowsFistMovement(int32 Mask, int32 Hand)
{
  return Mask>=0 && Mask<=3 && (Mask & (1 << Hand))!=0;
}

// A stroke moves the player opposite the tracked wrist displacement. Positions
// are relative to the pawn, in world axes, so walking and head yaw cannot feed back.
struct FGrabPull
{
  static constexpr float MaxSpeed = 520.f;
  bool IsGripping() const { return bGrip; }

  FVector Update(float Dt, bool bTracked, float Curl, FVector Wrist, FVector Reach)
  {
    if (!bTracked || !FMath::IsFinite(Curl) || Wrist.ContainsNaN() || Reach.ContainsNaN() ||
        Dt <= 0.f || Dt > .1f || Reach.Z < -68.)
    {
      *this = {};
      return FVector::ZeroVector;
    }
    if (Curl >= .86f)
    {
      bGrip = false;
      OpenTime += Dt;
      Armed = OpenTime >= .04f ? .65f : 0.f;
      return FVector::ZeroVector;
    }
    OpenTime = 0.f;
    Wrist.Z = 0.;
    if (!bGrip)
    {
      Armed -= Dt;
      if (Armed > 0.f && Curl <= .69f && Reach.X > 12.)
      {
        bGrip = true;
        Anchor = Previous = Wrist;
      }
      return FVector::ZeroVector;
    }
    if (FVector::Distance(Previous,Wrist) > 4. + Dt*390.)
    {
      *this = {};
      return FVector::ZeroVector;
    }
    Previous = Wrist;
    const FVector Pull = Anchor-Wrist;
    const double Distance = Pull.Size();
    // Keep a constant margin so crossing it never emits a one-frame impulse.
    constexpr double Margin = 3.;
    if (Distance <= Margin) return FVector::ZeroVector;
    const FVector Stroke = Pull*(1.-Margin/Distance);
    Anchor -= Stroke;
    return (Stroke*7.).GetClampedToMaxSize(MaxSpeed*FMath::Min(Dt,.05f));
  }

  static FVector Combine(FVector Left, FVector Right)
  {
    return Left.SizeSquared() >= Right.SizeSquared() ? Left : Right;
  }

 private:
  FVector Anchor = FVector::ZeroVector;
  FVector Previous = FVector::ZeroVector;
  float OpenTime = 0.f, Armed = 0.f;
  bool bGrip = false;
};

// One per hand. Open the hand, then either
//  - reach out and close it: the place where it closes picks forward, left or right, or
//  - fold the fingers with the thumb up to walk backward.
// Walking goes on until the hand opens. Moving the fist afterwards changes nothing.
// Curl is the furthest fingertip-to-palm distance divided by the hand length. Thumb is the
// distance from thumb tip to index knuckle on the same scale, or 0 if it does not point up.
struct FFistWalk
{
  static constexpr float MaxSpeed = 200.f;

  bool IsWalking() const { return bWalking; }
  FVector GetDirection() const { return Direction; }
  float GetSpeed() const { return Speed; }

  // Reach is the wrist in head space: X forward, Y right, Z up, without head tilt.
  // Returns false when the hand is not clearly held ahead or to one side of its resting place.
  static bool PickSide(const FVector& Reach, bool bRightHand, float& OutYaw)
  {
    if (Reach.Z < -62.)
    {
      return false;  // Hanging beside the leg.
    }
    const double Forward = Reach.X - 18.;
    const double Right = Reach.Y - (bRightHand ? 18. : -18.);
    if (FMath::Abs(Forward) >= FMath::Abs(Right))
    {
      OutYaw = 0.f;
      return Forward >= 10.;
    }
    OutYaw = Right > 0. ? 90.f : -90.f;
    return FMath::Abs(Right) >= 15.;
  }

  void Update(float DeltaSeconds, bool bTracked, float Curl, float Thumb, const FVector& Reach,
      float ViewYaw, bool bRightHand)
  {
    if (!bTracked || Reach.ContainsNaN())
    {
      // Fists drop out of tracking now and then. Keep going through short gaps.
      MissingTime += DeltaSeconds;
      if (MissingTime > .3f)
      {
        *this = {};
      }
      return;
    }
    MissingTime = 0.f;

    // The folded fingers are looser with the thumb up, so that pose needs a wider opening to stop.
    if (Curl >= (bBackward ? .95f : .86f))
    {
      const float Held = OpenTime + DeltaSeconds;
      *this = {};
      OpenTime = Held;
      ArmedTime = OpenTime >= .1f ? 1.f : 0.f;
      return;
    }
    const bool bThumbUp = Thumb >= (bBackward ? .45f : .6f);
    if (!bWalking)
    {
      OpenTime = 0.f;
      ArmedTime -= DeltaSeconds;
      if (ArmedTime <= 0.f)
      {
        return;
      }
      // Fingers often fold before the thumb does, so wait to see whether it stays up.
      ThumbTime = bThumbUp && Curl < .8f ? ThumbTime + DeltaSeconds : 0.f;
      ClosedTime = Curl < .68f ? ClosedTime + DeltaSeconds : 0.f;
      float Side = 180.f;
      if (ThumbTime >= .2f)
      {
        bBackward = true;
        ThumbTime = 0.f;
      }
      else if (ThumbTime > 0.f || ClosedTime < .1f)
      {
        return;
      }
      else if (!PickSide(Reach, bRightHand, Side))
      {
        ArmedTime = 0.f;  // One try per opening, so a resting fist cannot drift into a walk.
        return;
      }
      bWalking = true;
      Direction = FRotator(0, ViewYaw + Side, 0).Vector();
    }
    else if (bBackward)
    {
      // Folding the thumb ends the pose. Ignore single bad frames.
      ThumbTime = bThumbUp ? 0.f : ThumbTime + DeltaSeconds;
      if (ThumbTime > .15f)
      {
        *this = {};
        return;
      }
    }
    Speed = FMath::Min(MaxSpeed, Speed + 800.f * DeltaSeconds);
  }

 private:
  FVector Direction = FVector::ZeroVector;
  float Speed = 0.f;
  float OpenTime = 0.f, ArmedTime = 0.f, ClosedTime = 0.f, ThumbTime = 0.f, MissingTime = 0.f;
  bool bWalking = false;
  bool bBackward = false;
};
