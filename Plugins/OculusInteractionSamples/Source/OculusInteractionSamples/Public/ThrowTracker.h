#pragma once

#include "CoreMinimal.h"

// Remembers the last few hand velocities. The fingers open slightly after the fastest
// moment of a throw, so the release uses that peak instead of the final frame.
struct FThrowTracker
{
  static constexpr double MinSpeed = 150., MaxSpeed = 1500.;

  // Position is relative to the player, so walking does not count as a throw.
  void Add(const FVector& Position, float DeltaSeconds)
  {
    if (Position.ContainsNaN() || DeltaSeconds <= UE_SMALL_NUMBER)
    {
      return;
    }
    if (bHasLast)
    {
      if (Recent.Num() == 6)
      {
        Recent.RemoveAt(0);
      }
      Recent.Add((Position - Last) / DeltaSeconds);
    }
    Last = Position;
    bHasLast = true;
  }

  FVector Release() const
  {
    int32 Peak = INDEX_NONE;
    for (int32 Index = 0; Index < Recent.Num(); ++Index)
    {
      if (Peak == INDEX_NONE || Recent[Index].SizeSquared() > Recent[Peak].SizeSquared())
      {
        Peak = Index;
      }
    }
    FVector Sum = FVector::ZeroVector;
    int32 Count = 0;
    for (int32 Index = FMath::Max(0, Peak - 1); Peak != INDEX_NONE && Index <= FMath::Min(Peak + 1, Recent.Num() - 1); ++Index)
    {
      Sum += Recent[Index];
      ++Count;
    }
    // Throws without any weight in the hand come out weak, so help a little.
    return Count ? (Sum / Count * 1.3).GetClampedToMaxSize(MaxSpeed) : FVector::ZeroVector;
  }

 private:
  TArray<FVector, TInlineAllocator<6>> Recent;
  FVector Last = FVector::ZeroVector;
  bool bHasLast = false;
};
