#include "PillarBurst.h"
#include "AlchemyWall.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

APillarBurst::APillarBurst()
{
  PrimaryActorTick.bCanEverTick = true;
  InitialLifeSpan = 1.45f;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("BurstOrigin")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Sheet(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Puff(TEXT("/Game/Gloves/M_SoftPuff.M_SoftPuff"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/Gloves/S_PillarBurst.S_PillarBurst"));
  static ConstructorHelpers::FObjectFinder<USoundAttenuation> Near(TEXT("/Game/Gloves/ATT_WallRise.ATT_WallRise"));
  Plane = Sheet.Object;
  Haze = Puff.Object;
  Crunch = Sound.Object;
  Attenuation = Near.Object;
}

void APillarBurst::Emit(FVector Foot, float HalfWidth, int32 Beat, bool bFinal)
{
  Dust.Init(*this,Plane,Haze,6);
  const FVector Out = GetActorUpVector();
  const FVector Along = GetActorForwardVector();
  const FVector Side = GetActorRightVector();
  const bool bHeavy = bFinal && Beat == 1;
  const float Pitch = (Beat == 0 ? 1.27f : Beat == 1 ? .96f : 1.12f) * (bFinal ? .86f : 1.f);
  if (Crunch)
    UGameplayStatics::PlaySoundAtLocation(this,Crunch,Foot+Out*12.,FRotator::ZeroRotator,
        bHeavy ? .72f : Beat == 1 ? .42f : .26f,Pitch*FMath::FRandRange(.96f,1.04f),0.f,Attenuation);

  FHitResult Origin;
  Origin.ImpactPoint = Foot;
  Origin.ImpactNormal = Out;
  for (double Sign : {-1.,1.})
  {
    const FVector Edge = Foot + Side*Sign*(HalfWidth+5.) + Out*10.;
    FSoftPuffs::FPuff Puff;
    Puff.Location = Edge;
    Puff.Velocity = Side*Sign*FMath::FRandRange(48.f,96.f) + Out*FMath::FRandRange(28.f,65.f)
        + FVector::UpVector*25. + Along*FMath::FRandRange(-24.f,24.f);
    Puff.Life = FMath::FRandRange(.8f,1.18f);
    Puff.StartSize = 38.f;
    Puff.EndSize = bHeavy ? 200.f : FMath::FRandRange(115.f,155.f);
    Puff.Opacity = bFinal ? .66f : .5f;
    Dust.Emit(Puff,FLinearColor(.26f,.21f,.155f));
    // Physics-only fragments belong to this short-lived actor, never to USpikeBlast.
    for (int32 I=0; I<2; ++I)
    {
      const FVector Position = Edge + Along*(I ? 15. : -15.);
      const double Scale = FMath::FRandRange(.065f,bHeavy ? .195f : .14f);
      AAlchemyWall::ThrowFragment(*this,Origin,FMath::VRand().ToOrientationQuat(),
          Position,FVector(Scale,Scale*.72,Scale*1.22),false);
    }
  }
}

void APillarBurst::Impact(FVector Point, FVector Direction, float Strength, bool bEnemy)
{
  // A compact dust cone at the fist, a broader impact behind the enemy.
  Dust.Init(*this,Plane,Haze,4);
  const FRotationMatrix Frame(Direction.Rotation());
  for (int32 I=0; I<4; ++I)
  {
    const FVector Radial = Frame.GetUnitAxis(I%2 ? EAxis::Y : EAxis::Z)*(I<2 ? 1. : -1.);
    FSoftPuffs::FPuff Puff;
    Puff.Location = Point + Direction*12. + Radial*10.;
    Puff.Velocity = Direction*(220.+Strength*210.) + Radial*(100.+Strength*65.);
    Puff.Life = bEnemy ? .46f : .25f;
    Puff.StartSize = 12.f;
    Puff.EndSize = (bEnemy ? 95.f : 45.f)*(1.f+.3f*Strength);
    Puff.Opacity = bEnemy ? .62f : .4f;
    Dust.Emit(Puff,FLinearColor(.31f,.25f,.18f));
  }
  if (Crunch)
    UGameplayStatics::PlaySoundAtLocation(this,Crunch,Point,FRotator::ZeroRotator,
        .65f+.3f*Strength,(bEnemy ? 1.02f : .89f)-.22f*Strength,0.f,Attenuation);
  SetLifeSpan(.7f);
}

void APillarBurst::WallSlam(float Strength)
{
  Dust.Init(*this,Plane,Haze,8);
  const FVector Out = GetActorUpVector();
  for (int32 I=0; I<8; ++I)
  {
    const FVector Ray = GetActorForwardVector().RotateAngleAxis(45.*I,Out);
    FSoftPuffs::FPuff Puff;
    Puff.Location = GetActorLocation()+Ray*22.+Out*12.;
    Puff.Velocity = Ray*FMath::FRandRange(105.,175.) + Out*(80.+Strength*65.) + FVector::UpVector*32.;
    Puff.Life = FMath::FRandRange(.65f,1.1f);
    Puff.StartSize = 32.f;
    Puff.EndSize = 115.f+Strength*55.f;
    Puff.Opacity = .64f;
    Dust.Emit(Puff,FLinearColor(.28f,.24f,.19f));
  }
  if (Crunch)
    UGameplayStatics::PlaySoundAtLocation(this,Crunch,GetActorLocation()+Out*12.,FRotator::ZeroRotator,
        .85f+.15f*Strength,.82f-.16f*Strength,0.f,Attenuation);
}

void APillarBurst::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
  Dust.Update(DeltaSeconds,Camera ? Camera->GetCameraLocation() : FVector::ZeroVector);
}
