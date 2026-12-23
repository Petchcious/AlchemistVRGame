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

void APillarBurst::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
  Dust.Update(DeltaSeconds,Camera ? Camera->GetCameraLocation() : FVector::ZeroVector);
}
