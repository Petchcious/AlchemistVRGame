#include "GloveFX.h"

#include "WaterLeak.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float HeatPerSnap = .2f;
constexpr float CoolingRate = .13f;   // Heat lost per second.
constexpr float SmokeHeat = .45f;
constexpr float ShakeSpeed = 220.f;   // cm/s. Faster than this flicks the water off.
constexpr float ShakeDrying = 4.f;
}

UGloveFX::UGloveFX()
{
  PrimaryComponentTick.bCanEverTick = false;
  static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Puff(TEXT("/Game/Gloves/M_SoftPuff.M_SoftPuff"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Hiss(
      TEXT("/Game/Gloves/FireSFX/S_FireSizzleSearLoopClip.S_FireSizzleSearLoopClip"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Spark(
      TEXT("/Game/Gloves/FireSFX/S_FireSnapSparkOnly.S_FireSnapSparkOnly"));
  Plane = PlaneAsset.Object;
  PuffMaterial = Puff.Object;
  Sizzle = Hiss.Object;
  DeadSpark = Spark.Object;
}

void UGloveFX::Bind(int32 Hand, UMaterialInstanceDynamic* Look)
{
  Looks[Hand & 1] = Look;
}

void UGloveFX::DissolveRing(const FVector& Palm, const FVector& Eye)
{
  Puffs.Init(*GetOwner(), Plane, PuffMaterial, 20);
  const FVector Normal = (Eye-Palm).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
  const auto Frame = FRotationMatrix::MakeFromZ(Normal);
  for (int32 I=0; I<9; ++I)
  {
    const float Angle = I * (2.f * PI / 9.f) + FMath::FRandRange(-.18f,.18f);
    const FVector Ray = Frame.TransformVector(FVector(FMath::Cos(Angle),FMath::Sin(Angle),0));
    FSoftPuffs::FPuff Spark;
    Spark.Location = Palm + Normal*3. + Ray*2.5;
    Spark.Velocity = Ray*FMath::FRandRange(24.,48.) + FVector::UpVector*18.;
    Spark.Life = FMath::FRandRange(.2f,.38f);
    Spark.StartSize = FMath::FRandRange(2.5f,4.f);
    Spark.EndSize = .25f;
    Spark.Opacity = 1.f;
    Puffs.Emit(Spark,FLinearColor(3.f,4.f,5.f));
  }
}

void UGloveFX::Steam(const FVector& Where, int32 Count, float Size)
{
  Puffs.Init(*GetOwner(), Plane, PuffMaterial, 20);
  for (int32 Index = 0; Index < Count; ++Index)
  {
    FSoftPuffs::FPuff Puff;
    Puff.Location = Where + FMath::VRand() * 3.;
    Puff.Velocity = FVector(FMath::FRandRange(-6., 6.), FMath::FRandRange(-6., 6.), FMath::FRandRange(16., 32.));
    Puff.Life = FMath::FRandRange(.7f, 1.2f);
    Puff.StartSize = Size * .5f;
    Puff.EndSize = Size * FMath::FRandRange(1.6f, 2.3f);
    Puff.Opacity = .4f;
    Puffs.Emit(Puff, FLinearColor(.62f, .66f, .7f));
  }
}

void UGloveFX::UpdateHand(int32 Hand, bool bTracked, FVector Palm, FVector IndexTip, FVector MiddleTip, float DeltaSeconds)
{
  FHand& State = Hands[Hand & 1];
  State.Heat = FMath::Max(0.f, State.Heat - CoolingRate * DeltaSeconds);
  const bool bWater = bTracked && AWaterLeak::TouchesAny(*GetWorld(), {Palm, IndexTip, MiddleTip});
  if (bWater)
  {
    if (!State.bInWater && State.Wet < WetSeconds - .5f)
    {
      // Hot gloves hiss louder and steam more.
      Steam(Palm, 4 + FMath::RoundToInt32(State.Heat * 5.f), 11.f);
      if (auto* Audio = UGameplayStatics::SpawnSoundAtLocation(this, Sizzle, Palm, FRotator::ZeroRotator,
          .55f + .45f * State.Heat, FMath::FRandRange(1.05f, 1.2f)))
      {
        Audio->FadeOut(1.4f, 0.f);
      }
    }
    State.Wet = WetSeconds;
    State.Heat = 0.f;
  }
  else if (State.Wet > 0.f)
  {
    // Relative to the player, so walking does not dry the gloves faster.
    const FVector Here = Palm - GetOwner()->GetActorLocation();
    const bool bShaking = bTracked && State.bHasLast && DeltaSeconds > UE_SMALL_NUMBER &&
        FVector::Distance(Here, State.Last) / DeltaSeconds > ShakeSpeed;
    State.Wet = FMath::Max(0.f, State.Wet - DeltaSeconds * (bShaking ? ShakeDrying : 1.f));
  }
  State.bInWater = bWater;
  State.bHasLast = bTracked;
  State.Last = Palm - GetOwner()->GetActorLocation();

  State.NextPuff -= DeltaSeconds;
  if (bTracked && State.NextPuff <= 0.f)
  {
    if (State.Wet > 0.f)
    {
      Steam(Palm, 1, 6.f);
      State.NextPuff = .3f;
    }
    else if (State.Heat >= SmokeHeat)
    {
      Puffs.Init(*GetOwner(), Plane, PuffMaterial, 20);
      FSoftPuffs::FPuff Puff;
      Puff.Location = FMath::RandBool() ? IndexTip : MiddleTip;
      Puff.Velocity = FVector(FMath::FRandRange(-3., 3.), FMath::FRandRange(-3., 3.), FMath::FRandRange(12., 20.));
      Puff.Life = FMath::FRandRange(.9f, 1.4f);
      Puff.StartSize = 1.2f;
      Puff.EndSize = 6.f;
      Puff.Opacity = .2f + .2f * State.Heat;
      Puffs.Emit(Puff, FLinearColor(.2f, .19f, .18f));
      State.NextPuff = FMath::Lerp(.34f, .13f, State.Heat);
    }
  }
  if (UMaterialInstanceDynamic* Look = Looks[Hand & 1])
  {
    Look->SetScalarParameterValue(TEXT("Heat"), State.Heat);
    Look->SetScalarParameterValue(TEXT("Wet"), FMath::Min(1.f, State.Wet / .6f));
  }
}

bool UGloveFX::Snap(int32 Hand, const FVector& Where)
{
  FHand& State = Hands[Hand & 1];
  if (State.Wet > 0.f)
  {
    UGameplayStatics::PlaySoundAtLocation(this, DeadSpark, Where, .8f, FMath::FRandRange(.78f, .86f));
    Steam(Where, 2, 5.f);
    return false;
  }
  State.Heat = FMath::Min(1.f, State.Heat + HeatPerSnap);
  return true;
}
