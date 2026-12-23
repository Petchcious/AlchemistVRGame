#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InventoryItemActor.generated.h"

class UInventoryItemDefinition;
class UStaticMeshComponent;

// A full-size item in the world. The pawn moves it while a hand pinches it.
UCLASS()
class AInventoryItemActor : public AActor
{
  GENERATED_BODY()

 public:
  AInventoryItemActor();

  static AInventoryItemActor* SpawnFor(UWorld& World, UInventoryItemDefinition* Item, const FTransform& Where,
                                       AActor* Owner);
  // Shared by the world item and the pouch miniatures so both look alike.
  // bPlainBody skips Item.Material and paints a darker tint, for a circle's disc under its face.
  static void ApplyLook(UStaticMeshComponent& Mesh, const UInventoryItemDefinition& Item, bool bPlainBody = false);
  // Scale that makes the item's preview Size centimetres across while keeping its proportions.
  static FVector FitScale(const UInventoryItemDefinition& Item, float Size);

  void SetItem(UInventoryItemDefinition* InItem);
  UInventoryItemDefinition* GetItem() const { return Item; }

  void SetHeld(bool bHeld);
  bool IsHeld() const { return bIsHeld; }
  void Throw(const FVector& Velocity);
  bool IsLooseExplosive() const;
  // Shrinks into the pocket, then destroys itself.
  void StoreAway(const FVector& Target);
  bool IsStoring() const { return StoreTime >= 0; }

  virtual void BeginPlay() override;
  virtual void Tick(float DeltaSeconds) override;

 private:
  UPROPERTY(VisibleAnywhere)
  TObjectPtr<UStaticMeshComponent> Mesh;

  UPROPERTY(EditAnywhere, Category="Item")
  TObjectPtr<UInventoryItemDefinition> Item;

  // Circles: the pattern plane laid on top of the physics disc.
  UPROPERTY(VisibleAnywhere)
  TObjectPtr<UStaticMeshComponent> Face;

  FVector StoreFrom = FVector::ZeroVector;
  FVector StoreTarget = FVector::ZeroVector;
  FVector StoreScale = FVector::OneVector;
  float StoreTime = -1;
  bool bIsHeld = false;
};
