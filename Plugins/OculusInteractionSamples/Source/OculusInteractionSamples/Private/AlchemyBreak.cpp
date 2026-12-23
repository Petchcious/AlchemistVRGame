#include "AlchemyBreak.h"

#include "AlchemyWall.h"
#include "WallSpike.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float FlashTime = .4f;
constexpr float MarkTime = 5.f;
}

AAlchemyBreak::AAlchemyBreak()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Surface")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Arc(TEXT("/Game/Gloves/M_WallArc.M_WallArc"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(
      TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Stone(TEXT("/Game/Gloves/S_WallRise.S_WallRise"));
  static ConstructorHelpers::FObjectFinder<USoundAttenuation> Near(TEXT("/Game/Gloves/ATT_WallRise.ATT_WallRise"));
  CrackMesh = Cube.Object;
  CrackBase = Plain.Object;
  Sound = Stone.Object;
  Attenuation = Near.Object;
  Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
  Flash->SetupAttachment(GetRootComponent());
  Flash->SetStaticMesh(Plane.Object);
  Flash->SetMaterial(0, Arc.Object);
  Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Flash->SetCastShadow(false);
  Flash->SetRelativeLocation(FVector(0, 0, 1.2));
  Flash->SetRelativeScale3D(FVector(.9));
  Cracks = CreateDefaultSubobject<USceneComponent>(TEXT("Cracks"));
  Cracks->SetupAttachment(GetRootComponent());
}

AAlchemyBreak* AAlchemyBreak::Break(AActor& Caster, const FHitResult& Hit)
{
  FActorSpawnParameters Params;
  Params.Owner = &Caster;
  auto* Effect = Caster.GetWorld()->SpawnActor<AAlchemyBreak>(Hit.ImpactPoint,
      FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator(), Params);
  // Push the rubble away from the hand instead of into the player's face.
  FHitResult Away = Hit;
  Away.ImpactNormal = -Hit.ImpactNormal;
  auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
  auto* Spike = Cast<AWallSpike>(Hit.GetActor());
  if (Wall)
  {
    Wall->Shatter(Away);
  }
  else if (Spike)
  {
    Spike->Shatter(Away);
  }
  if (Effect)
  {
    const bool bScenery = !Wall && !Spike;
    Effect->FlashFX = Effect->Flash->CreateDynamicMaterialInstance(0);
    if (bScenery)
    {
      Effect->MarkSurface(Hit);
    }
    Effect->SetLifeSpan(bScenery ? MarkTime : FlashTime);
    if (Effect->Sound)
    {
      UGameplayStatics::PlaySoundAtLocation(Effect, Effect->Sound, Hit.ImpactPoint, FRotator::ZeroRotator,
          bScenery ? .7f : 1.f, bScenery ? 1.5f : 1.25f, 0.f, Effect->Attenuation);
    }
  }
  return Effect;
}

void AAlchemyBreak::MarkSurface(const FHitResult& Hit)
{
  auto* Dark = UMaterialInstanceDynamic::Create(CrackBase, this);
  Dark->SetVectorParameterValue(TEXT("Color"), FLinearColor(.004f, .004f, .005f));
  constexpr int32 Rays = 7;
  for (int32 Ray = 0; Ray < Rays; ++Ray)
  {
    // Each crack is three shrinking pieces that bend a little.
    double Angle = 360. / Rays * Ray + FMath::FRandRange(-16., 16.);
    FVector From = FVector::ZeroVector;
    for (int32 Piece = 0; Piece < 3; ++Piece)
    {
      const double Length = FMath::FRandRange(7., 12.) * (1. - Piece * .22);
      const FVector To = From + FRotator(0, Angle, 0).Vector() * Length;
      auto* Crack = NewObject<UStaticMeshComponent>(this);
      Crack->SetupAttachment(Cracks);
      Crack->SetStaticMesh(CrackMesh);
      Crack->SetMaterial(0, Dark);
      Crack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Crack->SetCastShadow(false);
      Crack->SetRelativeLocationAndRotation((From + To) * .5, FRotator(0, Angle, 0));
      Crack->SetRelativeScale3D(FVector((Length + .5) * .01, .013 - Piece * .004, .008));
      Crack->RegisterComponent();
      From = To;
      Angle += FMath::FRandRange(-38., 38.);
    }
  }
  if (AActor* Debris = AAlchemyWall::CreateDebris(*GetWorld(), Hit.ImpactPoint))
  {
    for (int32 Index = 0; Index < 9; ++Index)
    {
      const FVector Offset(FMath::FRandRange(-13., 13.), FMath::FRandRange(-13., 13.), 7.);
      AAlchemyWall::ThrowFragment(*Debris, Hit, FMath::VRand().ToOrientationQuat(),
          GetActorTransform().TransformPosition(Offset), FVector(.09), false);
    }
  }
}

void AAlchemyBreak::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  Age += DeltaSeconds;
  if (FlashFX)
  {
    FlashFX->SetScalarParameterValue(TEXT("Progress"), .34f + .66f * FMath::SmoothStep(0.f, FlashTime, Age));
  }
  if (Age >= FlashTime)
  {
    Flash->SetVisibility(false);
  }
  const float Fade = FMath::Clamp((MarkTime - Age) / .7f, .01f, 1.f);
  if (Fade < 1.f)
  {
    Cracks->SetRelativeScale3D(FVector(Fade));
  }
}
