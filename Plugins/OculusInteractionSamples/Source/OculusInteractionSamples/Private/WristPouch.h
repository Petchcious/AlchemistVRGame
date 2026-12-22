#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InventoryComponent.h"
#include "WristPouch.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

// Miniatures for the pouch arc above the left palm and the two hip slots.
// Spawned once by the pawn; only moved, shown and hidden afterwards.
UCLASS(Transient, NotPlaceable)
class AWristPouch : public AActor
{
  GENERATED_BODY()

 public:
  AWristPouch();

  void Bind(UInventoryComponent* InInventory);
  void Refresh();

  // Lays the pouch slots on an arc above Palm, facing Eye.
  void ShowPouch(const FVector& Palm, const FVector& PalmNormal, const FVector& Eye);
  void HidePouch();
  void HighlightNearest(const FVector& Pinch, const FVector& Eye, float Reach);
  int32 GetHighlightedSlot() const { return HighlightedSlot; }
  bool IsPouchShown() const { return bPouchShown; }
  FVector GetSlotLocation(EInventoryPocket Pocket, int32 Index) const;

  // Hip slots stay invisible unless a hand comes close.
  void PlaceQuickSlots(const TArray<FVector>& Locations, const FVector& Eye, const TArray<bool>& bReveal);

 private:
  struct FSlotVisual
  {
    TObjectPtr<UStaticMeshComponent> Mesh;
    TObjectPtr<UTextRenderComponent> Label;
    bool bFlat = false;  // Circles face the eye with their flat side.
  };

  FSlotVisual MakeSlot(const TCHAR* Name);
  void UpdateSlot(FSlotVisual& Visual, const FInventorySlot& Slot, bool bShowEmpty);
  static void Place(FSlotVisual& Visual, const FVector& Location, const FVector& Eye);
  void SetShown(FSlotVisual& Visual, bool bShown) const;

  TWeakObjectPtr<UInventoryComponent> Inventory;
  TArray<FSlotVisual> PouchVisuals;
  TArray<FSlotVisual> QuickVisuals;
  TArray<FVector> QuickLocations;
  bool bPouchShown = false;
  int32 HighlightedSlot = INDEX_NONE;
  FVector HintLocation = FVector::ZeroVector;

  UPROPERTY()
  TObjectPtr<UTextRenderComponent> Hint;

  // Keeps the components referenced for GC; FSlotVisual itself is not reflected.
  UPROPERTY()
  TArray<TObjectPtr<UObject>> Owned;
};
