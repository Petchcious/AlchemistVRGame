#include "InventoryItemActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "InventoryItemDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr float StoreDuration = 0.15f;
}

AInventoryItemActor::AInventoryItemActor()
{
  PrimaryActorTick.bCanEverTick = true;
  PrimaryActorTick.bStartWithTickEnabled = false;
  Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
  SetRootComponent(Mesh);
  Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
  Mesh->SetSimulatePhysics(true);
}

AInventoryItemActor* AInventoryItemActor::SpawnFor(UWorld& World, UInventoryItemDefinition* Item,
                                                   const FTransform& Where, AActor* Owner)
{
  if (!Item)
  {
    return nullptr;
  }
  UClass* Class = Item->WorldClass ? Item->WorldClass.Get() : StaticClass();
  FActorSpawnParameters Params;
  Params.Owner = Owner;
  Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Actor = World.SpawnActor<AInventoryItemActor>(Class, Where, Params);
  if (Actor)
  {
    Actor->SetItem(Item);
  }
  return Actor;
}

void AInventoryItemActor::ApplyLook(UStaticMeshComponent& Target, const UInventoryItemDefinition& Definition,
                                    bool bPlainBody)
{
  UMaterialInterface* Base = Definition.Material && !bPlainBody
      ? Definition.Material.Get()
      : LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
  if (Base)
  {
    UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Base, &Target);
    Look->SetVectorParameterValue(TEXT("Color"), bPlainBody ? Definition.Tint * 0.35f : Definition.Tint);
    Target.SetMaterial(0, Look);
  }
}

FVector AInventoryItemActor::FitScale(const UInventoryItemDefinition& Definition, float Size)
{
  const UStaticMesh* Shape = Definition.GetPreviewMesh();
  // A separate preview mesh is shown as authored; the world mesh keeps its WorldScale shape.
  const FVector Base = Definition.PreviewMesh ? FVector::OneVector : Definition.WorldScale;
  const double Largest = Shape ? (Shape->GetBounds().BoxExtent * 2.0 * Base).GetMax() : 0.0;
  return Largest > UE_KINDA_SMALL_NUMBER ? Base * (Size / Largest) : Base;
}

void AInventoryItemActor::BeginPlay()
{
  Super::BeginPlay();
  // Items placed in a level get their look from the Item set in the details panel.
  if (Item && !Mesh->GetStaticMesh())
  {
    SetItem(Item);
  }
}

void AInventoryItemActor::SetItem(UInventoryItemDefinition* InItem)
{
  Item = InItem;
  if (!Item)
  {
    return;
  }
  if (Item->WorldMesh)
  {
    Mesh->SetStaticMesh(Item->WorldMesh);
  }
  Mesh->SetWorldScale3D(Item->WorldScale);
  const bool bPatterned = Item->ItemType == EInventoryItemType::Circle && Item->PreviewMesh && Item->Material;
  ApplyLook(*Mesh, *Item, bPatterned);
  if (bPatterned)
  {
    if (!Face)
    {
      Face = NewObject<UStaticMeshComponent>(this, TEXT("Face"));
      Face->SetupAttachment(Mesh);
      Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Face->SetCastShadow(false);
      Face->RegisterComponent();
    }
    Face->SetStaticMesh(Item->PreviewMesh);
    // Sit just above the disc's top cap (half its height plus 1 mm) whatever its thickness.
    const FBox Bounds = Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-50), FVector(50));
    const double Thickness = FMath::Max(Item->WorldScale.Z, UE_KINDA_SMALL_NUMBER);
    Face->SetRelativeLocation(FVector(0, 0, Bounds.Max.Z + 0.1 / Thickness));
    const FVector FaceSize = Item->PreviewMesh->GetBoundingBox().GetSize();
    const FVector DiscSize = Bounds.GetSize();
    Face->SetRelativeScale3D(FVector(DiscSize.X / FMath::Max(FaceSize.X, 1.0), DiscSize.Y / FMath::Max(FaceSize.Y, 1.0), 1.0));
    ApplyLook(*Face, *Item);
  }
  else if (Face)
  {
    Face->DestroyComponent();
    Face = nullptr;
  }
}

void AInventoryItemActor::SetHeld(bool bHeld)
{
  bIsHeld = bHeld;
  Mesh->SetSimulatePhysics(!bHeld);
  // Held items must not block the walk sweep, the wall touch or the snap fireball.
  Mesh->SetCollisionEnabled(bHeld ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
  if (!bHeld)
  {
    Mesh->WakeRigidBody();
  }
}

void AInventoryItemActor::Throw(const FVector& Velocity)
{
  SetHeld(false);
  Mesh->SetUseCCD(true);
  Mesh->SetAngularDamping(5.f);  // Stop close to where it lands instead of rolling on.
  Mesh->SetPhysicsLinearVelocity(Velocity);
  Mesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 360.);
}

bool AInventoryItemActor::IsLooseExplosive() const
{
  return Item && Item->bExplosive && !bIsHeld && !IsStoring() && !IsActorBeingDestroyed();
}

void AInventoryItemActor::StoreAway(const FVector& Target)
{
  SetHeld(true);
  bIsHeld = false;
  StoreFrom = GetActorLocation();
  StoreTarget = Target;
  StoreScale = GetActorScale3D();
  StoreTime = 0;
  SetActorTickEnabled(true);
}

void AInventoryItemActor::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  if (StoreTime < 0)
  {
    SetActorTickEnabled(false);
    return;
  }
  StoreTime += DeltaSeconds;
  const float Alpha = FMath::Clamp(StoreTime / StoreDuration, 0.f, 1.f);
  SetActorLocation(FMath::Lerp(StoreFrom, StoreTarget, Alpha));
  SetActorScale3D(StoreScale * FMath::Max(0.01f, 1.f - Alpha));
  if (Alpha >= 1.f)
  {
    Destroy();
  }
}
