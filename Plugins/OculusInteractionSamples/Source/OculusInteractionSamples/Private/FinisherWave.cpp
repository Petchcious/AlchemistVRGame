#include "FinisherWave.h"
#include "FireSentry.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AFinisherWave::AFinisherWave()
{
  PrimaryActorTick.bCanEverTick = true;
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wave(TEXT("/Game/Gloves/M_ShadowWave.M_ShadowWave"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ash(TEXT("/Game/Gloves/M_FinisherDust.M_FinisherDust"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rock(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  Stone = Cube.Object;
  RockMaterial = Rock.Object;
  DustMaterial = Ash.Object;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
  Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shockwave"));
  Ring->SetupAttachment(GetRootComponent());
  Ring->SetStaticMesh(Plane.Object);
  Ring->SetMaterial(0, Wave.Object);
  Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Ring->SetCastShadow(false);
  Ring->SetRelativeScale3D(FVector(11.));
  Ring->SetTranslucentSortPriority(1);
}

void AFinisherWave::Start(bool bIce, bool bFromEarth)
{
  bEarthquake=bFromEarth;
  SetLifeSpan(2.8f);
  const float Born = GetWorld()->GetTimeSeconds();
  auto Animate = [Born,bIce](UStaticMeshComponent* Mesh)
  {
    if (auto* Mat = Mesh->CreateDynamicMaterialInstance(0))
    {
      Mat->SetScalarParameterValue(TEXT("Born"), Born);
      Mat->SetScalarParameterValue(TEXT("Ice"), bIce ? 1.f : 0.f);
      Mat->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
    }
  };
  Animate(Ring);
  for (int32 I = 0; I < 12; ++I)
  {
    auto* Puff = NewObject<UStaticMeshComponent>(this);
    Puff->SetupAttachment(GetRootComponent());
    Puff->SetStaticMesh(Ring->GetStaticMesh());
    Puff->SetMaterial(0, DustMaterial);
    Puff->SetCastShadow(false);
    Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Puff->SetTranslucentSortPriority(2);
    Animate(Puff);
    Puff->RegisterComponent();
    Dust.Add(Puff);
  }
  const FVector Up = GetActorUpVector();
  for (int32 I = 0; I < 24; ++I)
  {
    const FVector Out = GetActorForwardVector().RotateAngleAxis(15.f*I + FMath::FRandRange(-6.f,6.f), Up);
    auto* Chip = NewObject<UStaticMeshComponent>(this);
    Chip->SetStaticMesh(Stone);
    Chip->SetMaterial(0, RockMaterial);
    Chip->SetCastShadow(false);
    Chip->SetGenerateOverlapEvents(false);
    Chip->SetCollisionObjectType(ECC_PhysicsBody);
    Chip->SetCollisionResponseToAllChannels(ECR_Ignore);
    Chip->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Chip->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    const FVector Position = GetActorLocation() + Out * FMath::FRandRange(40.f,105.f) + Up*19.;
    const FVector Size = FVector(1.,.69,.48)*FMath::FRandRange(.065f,.21f);
    Chip->SetWorldTransform(FTransform(FMath::VRand().Rotation(), Position, Size));
    Chip->RegisterComponent();
    Chip->SetSimulatePhysics(true);
    Chip->SetPhysicsLinearVelocity(Out*FMath::FRandRange(380.f,710.f) + Up*FMath::FRandRange(265.f,565.f));
    Chip->SetPhysicsAngularVelocityInDegrees(FMath::VRand()*FMath::FRandRange(400.f,960.f));
  }
}

void AFinisherWave::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  const bool bExpanding = Age < .85f;
  Age += DeltaSeconds;
  const float T = FMath::Min(Age/.85f,1.f);
  const float Front = 27.f + 484.f*T*(2.f-T);
  if (bExpanding)
  {
    for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It)
    {
      if (It->IsDefeated()) continue;
      const FVector Feet = It->GetActorLocation() - FVector::UpVector * 135.;
      const FVector Offset = Feet - GetActorLocation();
      const FVector Radial = FVector::VectorPlaneProject(Offset, GetActorUpVector());
      if (FMath::Abs(Offset.Dot(GetActorUpVector())) < 85. && Radial.SizeSquared() <= Front*Front)
      {
        if (bEarthquake)
        {
          // Stop the ground pulse at solid cover, and leave airborne targets to the snap combo.
          if (It->IsAirborne() || It->IsImprisoned()) continue;
          FHitResult Hit;
          const FVector Above=GetActorUpVector()*22.;
          if (GetWorld()->LineTraceSingleByChannel(Hit,GetActorLocation()+Above,Feet+Above,
              ECC_Visibility,FCollisionQueryParams(NAME_None,false,GetOwner())) &&
              !Cast<AFireSentry>(Hit.GetActor())) continue;
          It->KnockAway(Radial,AFireSentry::ELaunch::Wall);
        }
        else It->KnockAway(Radial);
      }
    }
  }
  if (Age >= .85f) Ring->SetVisibility(false);
  if (Age >= 1.7f)
  {
    for (auto& Puff : Dust) Puff->SetVisibility(false);
    SetActorTickEnabled(false);
    return;
  }
  const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
  const FVector Up = GetActorUpVector();
  for (int32 I = 0; I < Dust.Num(); ++I)
  {
    const FVector Out = GetActorForwardVector().RotateAngleAxis(I*360.f/Dust.Num(),Up);
    const FVector Point = GetActorLocation() + Out*(Front*(.71+.06*(I%3)) + Age*30.) + Up*(25.+Age*42.);
    const FVector Facing = Camera ? (Camera->GetCameraLocation()-Point).GetSafeNormal() : Out;
    const double Width = (1.55+.23*(I%4))*(.56+.62*T);
    Dust[I]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Up,Facing).ToQuat(), Point,
        FVector(Width*.66,Width,1.)));
  }
}
