#include "WaterLeak.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float StreamReach = 13.f;  // Hand joints this close to the falling water get wet.
}

AWaterLeak::AWaterLeak()
{
  PrimaryActorTick.bCanEverTick = false;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pool(TEXT("/Game/FMATunnel/M_FT_Puddle.M_FT_Puddle"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fall(TEXT("/Game/FMATunnel/M_FT_Drip.M_FT_Drip"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/FMATunnel/S_TunnelDripLoop.S_TunnelDripLoop"));
  const auto Piece = [&](const TCHAR* Name, UMaterialInterface* Material)
  {
    auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Mesh->SetupAttachment(GetRootComponent());
    Mesh->SetStaticMesh(Plane.Object);
    Mesh->SetMaterial(0, Material);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    return Mesh;
  };
  Puddle = Piece(TEXT("Puddle"), Pool.Object);
  Streams = {Piece(TEXT("StreamA"), Fall.Object), Piece(TEXT("StreamB"), Fall.Object)};
  Drips = CreateDefaultSubobject<UAudioComponent>(TEXT("Drips"));
  Drips->SetupAttachment(GetRootComponent());
  Drips->SetSound(Sound.Object);
  Layout();
}

void AWaterLeak::Layout()
{
  Puddle->SetRelativeLocation(FVector(0, 0, .8));
  Puddle->SetRelativeScale3D(FVector(PuddleRadius * .02f));
  for (int32 Index = 0; Index < Streams.Num(); ++Index)
  {
    // Local X points up once pitched, so the material's U runs along the fall.
    Streams[Index]->SetRelativeTransform(FTransform(FRotator(90, Index * 90, 0), FVector(0, 0, Height * .5f),
        FVector(Height * .01f, .16f, 1.f)));
  }
}

void AWaterLeak::OnConstruction(const FTransform& Transform)
{
  Super::OnConstruction(Transform);
  Layout();
}

void AWaterLeak::BeginPlay()
{
  Super::BeginPlay();
  // The vault gets lower toward the sides.
  FHitResult Ceiling;
  const FVector Floor = GetActorLocation();
  if (GetWorld()->LineTraceSingleByObjectType(Ceiling, Floor + FVector::UpVector * 100.,
      Floor + FVector::UpVector * 1500., FCollisionObjectQueryParams(ECC_WorldStatic)))
  {
    Height = Ceiling.ImpactPoint.Z - Floor.Z;
    Layout();
  }
}

bool AWaterLeak::IsInWater(const FVector& Point) const
{
  const FVector Local = Point - GetActorLocation();
  const double Away = Local.Size2D();
  return (Local.Z > -5. && Local.Z < Height && Away <= StreamReach) ||
         (FMath::Abs(Local.Z) <= 9. && Away <= PuddleRadius);
}

bool AWaterLeak::TouchesAny(UWorld& World, TConstArrayView<FVector> Points)
{
  for (TActorIterator<AWaterLeak> It(&World); It; ++It)
  {
    for (const FVector& Point : Points)
    {
      if (It->IsInWater(Point))
      {
        return true;
      }
    }
  }
  return false;
}
