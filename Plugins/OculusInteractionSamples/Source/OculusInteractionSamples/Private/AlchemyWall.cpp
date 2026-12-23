#include "AlchemyWall.h"
#include "WallSpike.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

FQuat AAlchemyWall::PlacementRotation(const FVector& Normal, const FQuat& View)
{
  if (Normal.Z > 0.7)
  {
    // Floor walls span local X. Use horizontal facing, independent of the reaching hand.
    FVector Forward = View.GetForwardVector();
    if (Forward.SizeSquared2D() < 0.03)
    {
      // Looking straight down makes projected gaze unstable. Use headset right instead.
      Forward = FVector::CrossProduct(View.GetRightVector(), FVector::UpVector);
    }
    return FRotationMatrix::MakeFromZY(FVector::UpVector, -Forward.GetSafeNormal2D()).ToQuat();
  }
  // Wall extensions grow along the surface normal, with local Y upright.
  return FRotationMatrix::MakeFromZY(Normal, FVector::UpVector).ToQuat();
}

FVector AAlchemyWall::ClearPlayer(const FTransform& Placement, FVector Eye, FVector Torso)
{
  const FVector Base = Placement.GetLocation();
  const FVector Scale = Placement.GetScale3D().GetAbs();
  const bool bFloor = Placement.GetUnitAxis(EAxis::Z).Z > .7;
  // Move along the thin axis, parallel to the casting surface. Local Y points back
  // toward the player on a floor. A wall extension can move to either side.
  const FVector Axis = Placement.GetUnitAxis(bFloor ? EAxis::Y : EAxis::X);
  const double HalfThickness = 12. * (bFloor ? Scale.Y : Scale.X);
  const double Head = FVector::DotProduct(Eye - Base, Axis);
  const double Body = FVector::DotProduct(Torso - Base, Axis);
  const double Side = bFloor || Head + Body >= 0. ? 1. : -1.;
  const double Shift = FMath::Max(0., HalfThickness + FMath::Max(32. - Head * Side, 27. - Body * Side));
  return Base - Axis * Side * Shift;
}

bool AAlchemyWall::SweepWalk(UWorld& World, FVector Start, FVector End, float HalfHeight,
                             FCollisionQueryParams Query, FHitResult& Hit)
{
  // Room-scale movement can put the capsule inside cover even after a safe cast.
  // Skip only initial penetrations, and still sweep against the next obstacle.
  while (World.SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility,
                                   FCollisionShape::MakeCapsule(18.f, HalfHeight), Query))
  {
    if (!Hit.bStartPenetrating || (!Cast<AAlchemyWall>(Hit.GetActor()) && !Cast<AWallSpike>(Hit.GetActor())))
    {
      return true;
    }
    Query.AddIgnoredActor(Hit.GetActor());
  }
  return false;
}

AAlchemyWall::AAlchemyWall()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Surface")));
  Stone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stone"));
  Stone->SetupAttachment(GetRootComponent());
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
      TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  Stone->SetStaticMesh(Cube.Object);
  Stone->SetMaterial(0, Material.Object);
  Stone->SetCollisionProfileName(TEXT("BlockAllDynamic"));
  Stone->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
  Stone->SetRelativeScale3D(FVector(0.01));

  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Arc(
      TEXT("/Game/Gloves/M_WallArc.M_WallArc"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Rise(
      TEXT("/Game/Gloves/S_WallRise.S_WallRise"));
  static ConstructorHelpers::FObjectFinder<USoundAttenuation> Attenuation(
      TEXT("/Game/Gloves/ATT_WallRise.ATT_WallRise"));
  RiseSound = Rise.Object;
  RiseAttenuation = Attenuation.Object;
  ArcPlane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WallArc"));
  ArcPlane->SetupAttachment(GetRootComponent());
  // Platform and pillar proportions should not stretch the circular glyph.
  ArcPlane->SetUsingAbsoluteScale(true);
  ArcPlane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  ArcPlane->SetCastShadow(false);
  ArcPlane->SetRelativeLocation(FVector(0, 0, 1));
  ArcPlane->SetRelativeScale3D(FVector(1.7f));
  if (Arc.Succeeded())
  {
    ArcPlane->SetStaticMesh(Plane.Object);
    ArcPlane->SetMaterial(0, Arc.Object);
  }
}

void AAlchemyWall::BeginPlay()
{
  Super::BeginPlay();
  PlayRiseEffects();
}

void AAlchemyWall::PlayRiseEffects()
{
  if (RiseSound)
  {
    UGameplayStatics::PlaySoundAtLocation(this, RiseSound, GetActorLocation(),
        FRotator::ZeroRotator, 1.f, 1.f, 0.f, RiseAttenuation);
  }
  if (ArcPlane->GetStaticMesh())
  {
    ArcMaterial = ArcPlane->CreateDynamicMaterialInstance(0);
    if (ArcMaterial)
    {
      ArcMaterial->SetScalarParameterValue(TEXT("Progress"), 0.f);
    }
  }
}

void AAlchemyWall::Shatter(const FHitResult& Hit)
{
  if (IsActorBeingDestroyed() || !Stone->IsCollisionEnabled())
  {
    return;
  }
  Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  if (AActor* Debris = CreateDebris(*GetWorld(),Hit.ImpactPoint))
  {
    // Split along the two broad axes of the current (possibly still growing) wall.
    const FTransform Wall = Stone->GetComponentTransform();
    const bool bFloor = GetActorUpVector().Z > 0.7;
    const int32 DebrisLayers = bPlatform ? 2 : 1;
    for (int32 Index = 0; Index < 20 * DebrisLayers; ++Index)
    {
      const double Across = (Index % 5 - 2) * 20.;
      const double Height = ((Index % 20) / 5 - 1.5) * 25.;
      const double Depth = bPlatform ? (Index < 20 ? -25. : 25.) : 0.;
      const FVector Local = bFloor ? FVector(Across, Depth, Height) : FVector(Depth, Across, Height);
      const FVector Position = Wall.TransformPosition(Local);
      const FVector Cell = Wall.GetScale3D() * (bFloor ? FVector(.2, 1./DebrisLayers, .25) : FVector(1./DebrisLayers, .2, .25));
      ThrowFragment(*Debris, Hit, Wall.GetRotation(), Position, Cell, bPlatform);
    }
  }
  Destroy();
}

AActor* AAlchemyWall::CreateDebris(UWorld& World, FVector Impact)
{
  FActorSpawnParameters Params;
  Params.ObjectFlags |= RF_Transient;
  auto* Debris = World.SpawnActor<AActor>(Params);
  if (Debris)
  {
    auto* Origin = NewObject<USceneComponent>(Debris);
    Debris->SetRootComponent(Origin);
    Origin->SetWorldLocation(Impact);
    Origin->RegisterComponent();
    Debris->SetLifeSpan(2.4f);
  }
  return Debris;
}

void AAlchemyWall::ThrowFragment(AActor& Debris, const FHitResult& Hit, FQuat Rotation,
                                 FVector Position, FVector Cell, bool bHeavy)
{
  const auto* TemplateStone = GetDefault<AAlchemyWall>()->Stone.Get();
  const FVector Size = Cell * FVector(FMath::FRandRange(.35f,.95f), FMath::FRandRange(.4f,.95f),
                                     FMath::FRandRange(.38f,.95f));
  auto* Rock = NewObject<UStaticMeshComponent>(&Debris);
  Rock->SetStaticMesh(TemplateStone->GetStaticMesh());
  Rock->SetMaterial(0, TemplateStone->GetMaterial(0));
  Rock->SetWorldTransform(FTransform(Rotation, Position, Size.ComponentMax(FVector(.025))));
  Rock->SetCastShadow(false);
  Rock->SetGenerateOverlapEvents(false);
  Rock->SetCollisionObjectType(ECC_PhysicsBody);
  Rock->SetCollisionResponseToAllChannels(ECR_Ignore);
  Rock->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
  Rock->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
  Rock->RegisterComponent();
  Rock->SetSimulatePhysics(true);
  const FVector Outward = (Position - Hit.ImpactPoint + Hit.ImpactNormal * 45.).GetSafeNormal();
  const FVector Kick = Outward * FMath::FRandRange(220.f, 510.f) + FMath::VRand() * 125.f;
  Rock->SetPhysicsLinearVelocity(bHeavy ? Kick * 1.55 + FVector::UpVector * 490.
                                           : Kick + FVector::UpVector * 270.);
  Rock->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(200.f, 740.f));
}

void AAlchemyWall::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  Age += DeltaSeconds;
  const float Progress = FMath::SmoothStep(0.0f, GrowthDuration, Age);
  if (ArcMaterial)
  {
    ArcMaterial->SetScalarParameterValue(TEXT("Progress"), Age / GrowthDuration);
  }
  const bool bFloor = GetActorUpVector().Z > 0.7;
  const float Length = FMath::Max(1.0f, Progress * (bFloor ? 185.0f : 125.0f));
  // Keep the base on the touched plane as the far edge grows outward.
  Stone->SetRelativeLocation(FVector(0, 0, Length * 0.5f));
  Stone->SetRelativeScale3D(FVector(bFloor ? 2.0f : 0.24f, bFloor ? 0.24f : 1.8f, Length / 100.0f));
  if (IsFullyRaised())
  {
    ArcPlane->DestroyComponent();
    ArcPlane = nullptr;
    ArcMaterial = nullptr;
    SetActorTickEnabled(false);
  }
}
