#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

class UInventoryItemDefinition;

UENUM(BlueprintType)
enum class EInventoryPocket : uint8
{
  Pouch,
  Quick,
};

USTRUCT(BlueprintType)
struct FInventorySlot
{
  GENERATED_BODY()

  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
  TObjectPtr<UInventoryItemDefinition> Item;

  UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
  int32 Count = 0;

  bool IsEmpty() const { return !Item || Count <= 0; }
};

DECLARE_MULTICAST_DELEGATE(FOnInventoryChanged);

// Item counts only; showing them is up to whoever listens to OnInventoryChanged.
UCLASS(ClassGroup=(Inventory), meta=(BlueprintSpawnableComponent))
class OCULUSINTERACTIONSAMPLES_API UInventoryComponent : public UActorComponent
{
  GENERATED_BODY()

 public:
  UInventoryComponent();

  // Fills matching stacks first, then empty slots. Returns how many did not fit.
  UFUNCTION(BlueprintCallable, Category="Inventory")
  int32 TryAdd(UInventoryItemDefinition* Item, int32 Count = 1);

  // Adds to one slot only. Returns how many did not fit.
  UFUNCTION(BlueprintCallable, Category="Inventory")
  int32 TryAddToSlot(EInventoryPocket Pocket, int32 Index, UInventoryItemDefinition* Item, int32 Count = 1);

  // Removes one item and returns its definition, or null if the slot is empty.
  UFUNCTION(BlueprintCallable, Category="Inventory")
  UInventoryItemDefinition* TakeOne(EInventoryPocket Pocket, int32 Index);

  UFUNCTION(BlueprintPure, Category="Inventory")
  int32 CountOf(const UInventoryItemDefinition* Item) const;

  // Wears Circle; returns the circle it replaced (the caller puts it somewhere), or null.
  UFUNCTION(BlueprintCallable, Category="Inventory")
  UInventoryItemDefinition* EquipCircle(UInventoryItemDefinition* Circle);
  UInventoryItemDefinition* UnequipCircle();
  UInventoryItemDefinition* GetActiveCircle() const { return ActiveCircle; }

  bool HasIngredients(const TArray<struct FInventoryCost>& Cost) const;
  // All or nothing: returns false and removes nothing when anything is short.
  bool ConsumeIngredients(const TArray<struct FInventoryCost>& Cost);

  const TArray<FInventorySlot>& GetSlots(EInventoryPocket Pocket) const
  {
    return Pocket == EInventoryPocket::Pouch ? PouchSlots : QuickSlots;
  }

  FOnInventoryChanged OnInventoryChanged;

 private:
  TArray<FInventorySlot>& Slots(EInventoryPocket Pocket)
  {
    return Pocket == EInventoryPocket::Pouch ? PouchSlots : QuickSlots;
  }

  static int32 Fill(FInventorySlot& Slot, UInventoryItemDefinition* Item, int32 Count);

  UPROPERTY(VisibleAnywhere, Category="Inventory")
  TArray<FInventorySlot> PouchSlots;

  UPROPERTY(VisibleAnywhere, Category="Inventory")
  TArray<FInventorySlot> QuickSlots;

  UPROPERTY(VisibleAnywhere, Category="Inventory")
  TObjectPtr<UInventoryItemDefinition> ActiveCircle;
};
