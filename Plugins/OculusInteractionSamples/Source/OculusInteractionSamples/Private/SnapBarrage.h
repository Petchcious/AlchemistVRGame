#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SnapBarrage.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// Index finger straight, the other three folded. Distances are fingertip to palm divided by
// the hand length, like FFistWalk. The thumb is free.
struct FPointPose
{
  void Update(float DeltaSeconds, bool bTracked, float Index, float Middle, float Ring, float Pinky)
  {
    Blocked = FMath::Max(0.f, Blocked - DeltaSeconds);
    if (!bTracked)
    {
      Missing += DeltaSeconds;
      if (Missing > .1f)
      {
        Reset();
      }
      return;
    }
    Missing = 0.f;
    const float Folded = FMath::Max3(Middle, Ring, Pinky);
    // Looser limits once formed, so a trembling finger does not drop the aim.
    bPosed = bPosed ? Index >= .8f && Folded <= .72f : Index >= .88f && Folded <= .65f;
    Held = bPosed && Blocked <= 0.f ? Held + DeltaSeconds : 0.f;
  }

  // A finished snap leaves the hand in nearly this pose. It must not start aiming by itself.
  void BlockAfterSnap()
  {
    Blocked = .6f;
    Held = 0.f;
  }

  void Reset()
  {
    bPosed = false;
    Held = 0.f;
  }

  bool IsPosed() const { return bPosed; }
  bool IsPointing() const { return Held >= .1f; }

 private:
  float Held = 0.f, Blocked = 0.f, Missing = 0.f;
  bool bPosed = false;
};

struct FBarrageMark
{
  TWeakObjectPtr<AActor> Actor;
  FVector LocalOffset = FVector::ZeroVector;
};

// Marks in the order they were made. The first one in is the first one to blow up.
struct FMarkQueue
{
  static constexpr int32 MaxMarks = 5;
  static constexpr float Lifetime = 5.f;
  static constexpr float Dwell = .08f;
  static constexpr float StackInterval = .32f;

  // False once the target is gone, defeated, picked up or already exploding.
  static bool IsTarget(const AActor* Actor);
  static bool Locate(const FBarrageMark& Mark, FVector& OutPoint);

  // Call every frame with the aimed target, or null. Returns true when a mark was added.
  bool Track(AActor* Target, const FVector& Point, float DeltaSeconds);
  void Update(float DeltaSeconds);
  bool Pop(FBarrageMark& OutMark);
  TArray<FBarrageMark> PopAll();
  // Restarts the countdown without adding a mark.
  void Refresh() { TimeLeft = Lifetime; }
  void Clear();
  const TArray<FBarrageMark>& Get() const { return Marks; }

 private:
  TArray<FBarrageMark> Marks;
  TWeakObjectPtr<AActor> Current;
  float AimTime = 0.f;
  float TimeLeft = 0.f;
};

// Aiming beam, mark circles and target search for the snap barrage. Hand 0 is left, 1 is right.
UCLASS()
class USnapBarrage : public UActorComponent
{
  GENERATED_BODY()

 public:
  static constexpr double Range = 1200.;
  static constexpr double AssistDegrees = 7.;

  USnapBarrage();

  // Fingers: index, middle, ring, pinky. Base and Tip are the index finger in world space.
  UFUNCTION(BlueprintCallable, Category="Barrage")
  void UpdateHand(int32 Hand, bool bCanPoint, FVector4 Fingers, FVector Base, FVector Tip, float DeltaSeconds);
  UFUNCTION(BlueprintCallable, Category="Barrage")
  void UpdateMarks(FVector Eye, float DeltaSeconds);
  void Clear();
  // Stops aiming but keeps the marks.
  void StopAiming();
  void BlockAfterSnap(int32 Hand) { Hands[Hand & 1].Pose.BlockAfterSnap(); }

  bool IsPosed(int32 Hand) const { return Hands[Hand & 1].Pose.IsPosed(); }
  UFUNCTION(BlueprintPure, Category="Barrage")
  bool IsPointing(int32 Hand) const { return Hands[Hand & 1].Pose.IsPointing(); }
  UFUNCTION(BlueprintPure, Category="Barrage")
  int32 CountMarks() const { return Marks.Get().Num(); }
  int32 GetLastHand() const { return LastHand; }
  FMarkQueue& GetQueue() { return Marks; }

  AActor* FindTarget(const FVector& Eye, const FVector& Tip, const FVector& Direction, FVector& OutPoint) const;

 private:
  struct FHand
  {
    FPointPose Pose;
    FVector Tip = FVector::ZeroVector;
    FVector Direction = FVector::ZeroVector;
  };

  void Draw(const FVector& Eye, const FVector* From, const FVector& To);
  UStaticMeshComponent* AddPlane(UMaterialInterface* Material);

  FHand Hands[2];
  FMarkQueue Marks;
  int32 LastHand = INDEX_NONE;
  float Pops[FMarkQueue::MaxMarks] = {};

  UPROPERTY(Transient)
  TObjectPtr<UStaticMeshComponent> Beam;

  UPROPERTY(Transient)
  TArray<TObjectPtr<UStaticMeshComponent>> Circles;

  UPROPERTY()
  TObjectPtr<UStaticMesh> Plane;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> BeamMaterial;

  UPROPERTY()
  TObjectPtr<UMaterialInterface> CircleMaterial;

  UPROPERTY()
  TObjectPtr<class USoundBase> LockSound;
};
