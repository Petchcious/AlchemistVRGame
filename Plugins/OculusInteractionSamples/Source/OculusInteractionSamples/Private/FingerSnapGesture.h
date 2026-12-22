#pragma once

// Distances are divided by the wrist-to-middle-knuckle length.
struct FFingerSnapGesture
{
  void Missing(float DeltaSeconds)
  {
    MissingTime += DeltaSeconds;
    if (MissingTime > .15f)
    {
      *this = {};
    }
  }

  bool Update(float DeltaSeconds, float PinchGap, float PalmDistance)
  {
    constexpr float ContactGap = 0.30f;
    constexpr float ReleaseGap = 0.35f;
    constexpr float ReleaseWindow = 0.19f;

    // A missed frame can bridge a snap, but cannot trigger one on its own.
    const float Gap = MissingTime;
    MissingTime = 0.f;
    if (DeltaSeconds <= 0.0f || DeltaSeconds + Gap > ReleaseWindow)
    {
      *this = {};
      return false;
    }

    if (Phase == EPhase::Cooldown)
    {
      Elapsed += DeltaSeconds + Gap;
      if (Elapsed >= 0.22f && PinchGap >= ReleaseGap)
      {
        Phase = EPhase::Ready;
      }
      return false;
    }

    if (PinchGap <= ContactGap || (Phase == EPhase::Contact && PinchGap < ReleaseGap))
    {
      // Preserve the pre-release pose while the middle finger starts to curl.
      const float Previous = ContactDistance - (DeltaSeconds + Gap) * .85f;
      ContactDistance = Phase == EPhase::Contact && Previous > PalmDistance ? Previous : PalmDistance;
      Phase = EPhase::Contact;
      Elapsed = 0.0f;
      return false;
    }

    if (Phase == EPhase::Ready)
    {
      return false;
    }

    Phase = EPhase::Release;
    Elapsed += DeltaSeconds + Gap;
    const float Travel = ContactDistance - PalmDistance;
    if (Elapsed <= ReleaseWindow && PinchGap >= ReleaseGap && PalmDistance <= 0.88f &&
        Travel >= 0.15f && Travel >= 1.45f * Elapsed)
    {
      Phase = EPhase::Cooldown;
      Elapsed = 0.0f;
      return true;
    }

    if (Elapsed >= ReleaseWindow)
    {
      Phase = EPhase::Ready;
    }
    return false;
  }

 private:
  enum class EPhase { Ready, Contact, Release, Cooldown };
  EPhase Phase = EPhase::Ready;
  float ContactDistance = 0.0f;
  float Elapsed = 0.0f;
  float MissingTime = 0.0f;
};
