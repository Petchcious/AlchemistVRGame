#include "InventoryComponent.h"

#include "InventoryItemDefinition.h"

UInventoryComponent::UInventoryComponent()
{
  PrimaryComponentTick.bCanEverTick = false;
  PouchSlots.SetNum(1);  // One stack of throwable sulfur.
  QuickSlots.SetNum(2);
}

int32 UInventoryComponent::Fill(FInventorySlot& Slot, UInventoryItemDefinition* Item, int32 Count)
{
  if (Slot.IsEmpty())
  {
    Slot.Item = Item;
    Slot.Count = 0;
  }
  else if (Slot.Item != Item)
  {
    return Count;
  }
  const int32 Moved = FMath::Min(Count, Item->GetStackLimit() - Slot.Count);
  if (Moved <= 0)
  {
    return Count;
  }
  Slot.Count += Moved;
  return Count - Moved;
}

int32 UInventoryComponent::TryAdd(UInventoryItemDefinition* Item, int32 Count)
{
  if (!Item || Count <= 0)
  {
    return FMath::Max(Count, 0);
  }
  const int32 Before = Count;
  for (FInventorySlot& Slot : PouchSlots)
  {
    if (Count > 0 && !Slot.IsEmpty() && Slot.Item == Item)
    {
      Count = Fill(Slot, Item, Count);
    }
  }
  for (FInventorySlot& Slot : PouchSlots)
  {
    if (Count > 0 && Slot.IsEmpty())
    {
      Count = Fill(Slot, Item, Count);
    }
  }
  if (Count != Before)
  {
    OnInventoryChanged.Broadcast();
  }
  return Count;
}

int32 UInventoryComponent::TryAddToSlot(EInventoryPocket Pocket, int32 Index, UInventoryItemDefinition* Item,
                                        int32 Count)
{
  TArray<FInventorySlot>& Target = Slots(Pocket);
  if (!Item || Count <= 0 || !Target.IsValidIndex(Index))
  {
    return FMath::Max(Count, 0);
  }
  const int32 Left = Fill(Target[Index], Item, Count);
  if (Left != Count)
  {
    OnInventoryChanged.Broadcast();
  }
  return Left;
}

UInventoryItemDefinition* UInventoryComponent::TakeOne(EInventoryPocket Pocket, int32 Index)
{
  TArray<FInventorySlot>& Target = Slots(Pocket);
  if (!Target.IsValidIndex(Index) || Target[Index].IsEmpty())
  {
    return nullptr;
  }
  FInventorySlot& Slot = Target[Index];
  UInventoryItemDefinition* Item = Slot.Item;
  if (--Slot.Count <= 0)
  {
    Slot = FInventorySlot();
  }
  OnInventoryChanged.Broadcast();
  return Item;
}

int32 UInventoryComponent::CountOf(const UInventoryItemDefinition* Item) const
{
  int32 Total = 0;
  for (const TArray<FInventorySlot>* Pocket : {&PouchSlots, &QuickSlots})
  {
    for (const FInventorySlot& Slot : *Pocket)
    {
      Total += Slot.Item == Item ? Slot.Count : 0;
    }
  }
  return Total;
}

UInventoryItemDefinition* UInventoryComponent::EquipCircle(UInventoryItemDefinition* Circle)
{
  if (!Circle || Circle->ItemType != EInventoryItemType::Circle)
  {
    return Circle;
  }
  UInventoryItemDefinition* Previous = ActiveCircle;
  ActiveCircle = Circle;
  OnInventoryChanged.Broadcast();
  return Previous;
}

UInventoryItemDefinition* UInventoryComponent::UnequipCircle()
{
  UInventoryItemDefinition* Previous = ActiveCircle;
  if (Previous)
  {
    ActiveCircle = nullptr;
    OnInventoryChanged.Broadcast();
  }
  return Previous;
}

bool UInventoryComponent::HasIngredients(const TArray<FInventoryCost>& Cost) const
{
  TMap<const UInventoryItemDefinition*, int32> Needed;
  for (const FInventoryCost& Entry : Cost)
  {
    if (Entry.Item && Entry.Count > 0)
    {
      Needed.FindOrAdd(Entry.Item) += Entry.Count;
    }
  }
  for (const TPair<const UInventoryItemDefinition*, int32>& Pair : Needed)
  {
    if (CountOf(Pair.Key) < Pair.Value)
    {
      return false;
    }
  }
  return true;
}

bool UInventoryComponent::ConsumeIngredients(const TArray<FInventoryCost>& Cost)
{
  if (!HasIngredients(Cost))
  {
    return false;
  }
  bool bChanged = false;
  for (const FInventoryCost& Entry : Cost)
  {
    if (!Entry.Item || Entry.Count <= 0)
    {
      continue;
    }
    int32 Left = Entry.Count;
    // Take from the smallest stacks first so partial stacks clear out.
    for (TArray<FInventorySlot>* Pocket : {&QuickSlots, &PouchSlots})
    {
      TArray<int32> Order;
      for (int32 Index = 0; Index < Pocket->Num(); ++Index)
      {
        if ((*Pocket)[Index].Item == Entry.Item && (*Pocket)[Index].Count > 0)
        {
          Order.Add(Index);
        }
      }
      Order.Sort([Pocket](int32 A, int32 B) { return (*Pocket)[A].Count < (*Pocket)[B].Count; });
      for (int32 Index : Order)
      {
        FInventorySlot& Slot = (*Pocket)[Index];
        const int32 Taken = FMath::Min(Left, Slot.Count);
        Slot.Count -= Taken;
        Left -= Taken;
        bChanged |= Taken > 0;
        if (Slot.Count <= 0)
        {
          Slot = FInventorySlot();
        }
      }
    }
  }
  if (bChanged)
  {
    OnInventoryChanged.Broadcast();
  }
  return true;
}
