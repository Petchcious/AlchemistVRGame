#pragma once
#include "Engine/World.h"

namespace HandCover
{
// Keep the sampled joint on the player's side even if tracking skips across a thin wall.
inline FVector Correction(UWorld& World, const FCollisionQueryParams& Query,
                          FVector Eye, FVector Point, float Radius)
{
  FHitResult Hit;
  if (!Point.ContainsNaN() && World.SweepSingleByChannel(Hit, Eye, Point, FQuat::Identity,
      ECC_Visibility, FCollisionShape::MakeSphere(Radius), Query) && !Hit.bStartPenetrating)
  {
    return Hit.Location - Point;
  }
  return FVector::ZeroVector;
}
}
