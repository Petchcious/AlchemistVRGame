#include "WristPouch.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "InventoryItemActor.h"
#include "InventoryItemDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr float ArcRadius = 13.0f;
constexpr float ArcLift = 4.0f;
constexpr float ArcSpan = 120.0f;  // Degrees covered by the pouch slots.
}

AWristPouch::AWristPouch()
{
  PrimaryActorTick.bCanEverTick = false;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
  Hint = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ItemHint"));
  Hint->SetupAttachment(GetRootComponent());
  Hint->SetHorizontalAlignment(EHTA_Center);
  Hint->SetVerticalAlignment(EVRTA_TextCenter);
  Hint->SetWorldSize(1.8f);
  Hint->SetCastShadow(false);
  Hint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Hint->SetVisibility(false);
}

AWristPouch::FSlotVisual AWristPouch::MakeSlot(const TCHAR* Name)
{
  FSlotVisual Visual;
  Visual.Mesh = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), Name));
  Visual.Mesh->SetupAttachment(GetRootComponent());
  Visual.Mesh->SetUsingAbsoluteLocation(true);
  Visual.Mesh->SetUsingAbsoluteRotation(true);
  Visual.Mesh->SetUsingAbsoluteScale(true);
  Visual.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Visual.Mesh->SetCastShadow(false);
  Visual.Mesh->SetVisibility(false);
  Visual.Mesh->RegisterComponent();

  Visual.Label = NewObject<UTextRenderComponent>(this);
  Visual.Label->SetupAttachment(Visual.Mesh);
  Visual.Label->SetUsingAbsoluteScale(true);
  Visual.Label->SetHorizontalAlignment(EHTA_Center);
  Visual.Label->SetVerticalAlignment(EVRTA_TextCenter);
  Visual.Label->SetWorldSize(1.6f);
  Visual.Label->SetTextRenderColor(FColor::White);
  Visual.Label->SetCastShadow(false);
  Visual.Label->SetVisibility(false);
  Visual.Label->RegisterComponent();
  Owned.Add(Visual.Mesh);
  Owned.Add(Visual.Label);
  return Visual;
}

void AWristPouch::Bind(UInventoryComponent* InInventory)
{
  if (PouchVisuals.IsEmpty())
  {
    for (int32 Index = 0; Index < InInventory->GetSlots(EInventoryPocket::Pouch).Num(); ++Index)
    {
      PouchVisuals.Add(MakeSlot(TEXT("PouchSlot")));
    }
    for (int32 Index = 0; Index < InInventory->GetSlots(EInventoryPocket::Quick).Num(); ++Index)
    {
      QuickVisuals.Add(MakeSlot(TEXT("QuickSlot")));
    }
    QuickLocations.SetNumZeroed(QuickVisuals.Num());
  }
  Inventory = InInventory;
  InInventory->OnInventoryChanged.AddUObject(this, &AWristPouch::Refresh);
  Refresh();
}

void AWristPouch::UpdateSlot(FSlotVisual& Visual, const FInventorySlot& Slot, bool bShowEmpty)
{
  UStaticMeshComponent& Mesh = *Visual.Mesh;
  UStaticMesh* Shape = Slot.IsEmpty() ? nullptr : Slot.Item->GetPreviewMesh();
  if (!Shape)
  {
    Mesh.SetStaticMesh(bShowEmpty ? LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")) : nullptr);
    Mesh.SetWorldScale3D(FVector(0.012));
    if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(
            nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
    {
      UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Base, &Mesh);
      Look->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 0.27f, 0.3f));
      Mesh.SetMaterial(0, Look);
    }
    Visual.Label->SetText(FText::GetEmpty());
    Visual.bFlat = false;
    return;
  }
  Mesh.SetStaticMesh(Shape);
  Visual.bFlat = Slot.Item->ItemType == EInventoryItemType::Circle;
  // Fit the miniature to PreviewSize no matter how large the source mesh is.
  Mesh.SetWorldScale3D(AInventoryItemActor::FitScale(*Slot.Item, Slot.Item->PreviewSize));
  AInventoryItemActor::ApplyLook(Mesh, *Slot.Item);
  Visual.Label->SetText(Slot.Count > 1 ? FText::AsNumber(Slot.Count) : FText::GetEmpty());
}

void AWristPouch::Refresh()
{
  const UInventoryComponent* Source = Inventory.Get();
  if (!Source)
  {
    return;
  }
  const TArray<FInventorySlot>& Pouch = Source->GetSlots(EInventoryPocket::Pouch);
  for (int32 Index = 0; Index < PouchVisuals.Num() && Index < Pouch.Num(); ++Index)
  {
    UpdateSlot(PouchVisuals[Index], Pouch[Index], true);
  }
  const TArray<FInventorySlot>& Quick = Source->GetSlots(EInventoryPocket::Quick);
  for (int32 Index = 0; Index < QuickVisuals.Num() && Index < Quick.Num(); ++Index)
  {
    UpdateSlot(QuickVisuals[Index], Quick[Index], true);
  }
}

void AWristPouch::Place(FSlotVisual& Visual, const FVector& Location, const FVector& Eye)
{
  const FVector ToEye = (Eye - Location).GetSafeNormal();
  const FMatrix Facing = Visual.bFlat ? FRotationMatrix::MakeFromZX(ToEye, FVector::UpVector)
                                      : FRotationMatrix::MakeFromXZ(ToEye, FVector::UpVector);
  Visual.Mesh->SetWorldLocationAndRotation(Location, Facing.Rotator());
  // Text faces its +X; keep it just in front of the miniature.
  Visual.Label->SetWorldLocationAndRotation(Location + ToEye * 2.5f + FVector::UpVector * 2.2f, ToEye.Rotation());
}

void AWristPouch::SetShown(FSlotVisual& Visual, bool bShown) const
{
  Visual.Mesh->SetVisibility(bShown && Visual.Mesh->GetStaticMesh() != nullptr);
  Visual.Label->SetVisibility(bShown);
}

void AWristPouch::ShowPouch(const FVector& Palm, const FVector& PalmNormal, const FVector& Eye)
{
  const FVector Center = Palm + PalmNormal * ArcLift;
  const FVector ToEye = (Eye - Center).GetSafeNormal();
  FVector Up = FVector::VectorPlaneProject(FVector::UpVector, ToEye).GetSafeNormal();
  if (Up.IsNearlyZero())
  {
    Up = FVector::VectorPlaneProject(FVector::ForwardVector, ToEye).GetSafeNormal();
  }
  const FVector Right = FVector::CrossProduct(ToEye, Up).GetSafeNormal();
  HintLocation = Center + Up * (ArcRadius + 5.f);
  const int32 Count = PouchVisuals.Num();
  for (int32 Index = 0; Index < Count; ++Index)
  {
    const float Angle = FMath::DegreesToRadians(Count > 1 ? -ArcSpan * 0.5f + ArcSpan * Index / (Count - 1) : 0.f);
    const FVector Location = Center + (Right * FMath::Sin(Angle) + Up * FMath::Cos(Angle)) * ArcRadius;
    Place(PouchVisuals[Index], Location, Eye);
    SetShown(PouchVisuals[Index], true);
  }
  bPouchShown = true;
}

void AWristPouch::HighlightNearest(const FVector& Pinch, const FVector& Eye, float Reach)
{
  const auto& Slots = Inventory->GetSlots(EInventoryPocket::Pouch);
  double Best = Reach;
  int32 Next = INDEX_NONE;
  for (int32 Index = 0; Index < Slots.Num() && Reach > 0.f; ++Index)
  {
    const double Distance = FVector::Distance(Pinch, GetSlotLocation(EInventoryPocket::Pouch, Index));
    if (!Slots[Index].IsEmpty() && Distance <= Best)
    {
      Best = Distance;
      Next = Index;
    }
  }
  if (HighlightedSlot != Next)
  {
    if (HighlightedSlot != INDEX_NONE && !Slots[HighlightedSlot].IsEmpty())
    {
      const auto* Item = Slots[HighlightedSlot].Item.Get();
      PouchVisuals[HighlightedSlot].Mesh->SetWorldScale3D(AInventoryItemActor::FitScale(*Item, Item->PreviewSize));
    }
    HighlightedSlot = Next;
    Hint->SetVisibility(Next != INDEX_NONE);
    if (Next != INDEX_NONE)
    {
      const auto* Item = Slots[Next].Item.Get();
      PouchVisuals[Next].Mesh->SetWorldScale3D(AInventoryItemActor::FitScale(*Item, Item->PreviewSize * 1.28f));
      FString Text = Item->DisplayName.ToString();
      if (Item->ItemType == EInventoryItemType::Circle)
      {
        Text += Item->SummonMode == ECircleSummonMode::PalmThrust || Item->SummonMode == ECircleSummonMode::PalmVolley
            ? TEXT("  /  Clap + Push") : TEXT("  /  Clap + Touch");
      }
      else if (Item->bExplosive)
      {
        Text += TEXT("  /  Throw + Snap");
      }
      Hint->SetText(FText::FromString(Text));
    }
  }
  if (Next != INDEX_NONE)
  {
    Hint->SetWorldLocationAndRotation(HintLocation, (Eye - HintLocation).Rotation());
  }
}

void AWristPouch::HidePouch()
{
  HighlightNearest(FVector::ZeroVector, FVector::ZeroVector, 0.f);
  for (FSlotVisual& Visual : PouchVisuals)
  {
    SetShown(Visual, false);
  }
  bPouchShown = false;
}

FVector AWristPouch::GetSlotLocation(EInventoryPocket Pocket, int32 Index) const
{
  if (Pocket == EInventoryPocket::Quick)
  {
    return QuickLocations.IsValidIndex(Index) ? QuickLocations[Index] : FVector::ZeroVector;
  }
  return PouchVisuals.IsValidIndex(Index) ? PouchVisuals[Index].Mesh->GetComponentLocation() : FVector::ZeroVector;
}

void AWristPouch::PlaceQuickSlots(const TArray<FVector>& Locations, const FVector& Eye, const TArray<bool>& bReveal)
{
  for (int32 Index = 0; Index < QuickVisuals.Num(); ++Index)
  {
    if (!Locations.IsValidIndex(Index))
    {
      SetShown(QuickVisuals[Index], false);
      continue;
    }
    QuickLocations[Index] = Locations[Index];
    Place(QuickVisuals[Index], Locations[Index], Eye);
    SetShown(QuickVisuals[Index], bReveal.IsValidIndex(Index) && bReveal[Index]);
  }
}
