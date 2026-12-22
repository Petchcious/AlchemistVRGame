#include "FireSentry.h"
#include "IsdkSamplePawnClass.h"
#include "SnapFireball.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AFireSentry::AFireSentry()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  auto Piece = [&](FName Name, FVector Offset, FVector Scale, float Roll)
  {
    auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Mesh->SetupAttachment(GetRootComponent());
    Mesh->SetStaticMesh(Cube.Object);
    Mesh->SetMaterial(0, Stone.Object);
    Mesh->SetRelativeTransform(FTransform(FRotator(0, 0, Roll), Offset, Scale));
    Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
  };
  Piece(TEXT("Core"), FVector::ZeroVector, FVector(.45,.57,.57), 45);
  Piece(TEXT("LeftWing"), FVector(-8,-49,0), FVector(.27,.17,.82), -23);
  Piece(TEXT("RightWing"), FVector(-8,49,0), FVector(.27,.17,.82), 23);
  Piece(TEXT("Crown"), FVector(0,0,53), FVector(.18), 45);
}

void AFireSentry::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  auto* Player = Cast<AIsdkSamplePawnClass>(GetOwner());
  if (!IsValid(Player))
  {
    Destroy();
    return;
  }
  auto* Camera = Player->FindComponentByClass<UCameraComponent>();
  if (!Camera || Player->Health <= 0 || !Player->IsLocallyControlled())
  {
    UntilShot = 4.f;
    bCharging = false;
    return;
  }
  const FVector Aim = Camera->GetComponentLocation() - FVector::UpVector * 35. - GetActorLocation();
  SetActorRotation(Aim.Rotation());
  UntilShot -= DeltaSeconds;
  if (!bCharging && UntilShot <= 1.f)
  {
    ASnapFireball::Charge(*this);
    bCharging = true;
  }
  if (UntilShot <= 0.f)
  {
    // Start inside our own ignored mesh so even cover flush against it blocks the shot.
    const FTransform Shot(Aim.Rotation(), GetActorLocation());
    if (auto* Ball = GetWorld()->SpawnActorDeferred<ASnapFireball>(ASnapFireball::StaticClass(),
        Shot, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
      Ball->SetHostile();
      Ball->FinishSpawning(Shot);
    }
    UntilShot = 3.5f;
    bCharging = false;
  }
}
