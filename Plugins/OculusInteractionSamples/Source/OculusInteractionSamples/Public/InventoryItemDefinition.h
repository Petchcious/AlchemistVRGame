#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InventoryItemDefinition.generated.h"

class AInventoryItemActor;
class UMaterialInterface;
class UStaticMesh;

UENUM(BlueprintType)
enum class ECircleSummonMode : uint8
{
  // Clap, separate, touch a floor or wall: the summon grows from the touched surface.
  SurfaceTouch,
  // Clap, separate, push both palms forward: the summon launches from between the palms.
  PalmThrust,
  PalmVolley,
  // Clap, separate, touch: shatters player-made stone, only marks the scenery.
  SurfaceBreak,
  // Clap, separate, touch a floor or wall: stone spikes run to an enemy.
  SurfaceSpike,
};

USTRUCT(BlueprintType)
struct FInventoryCost
{
  GENERATED_BODY()

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  TObjectPtr<class UInventoryItemDefinition> Item;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
  int32 Count = 1;
};

UENUM(BlueprintType)
enum class EInventoryItemType : uint8
{
  Ingredient,
  Circle,
};

// One kind of item the player can carry. Stacks of the same definition share a slot.
UCLASS(BlueprintType)
class OCULUSINTERACTIONSAMPLES_API UInventoryItemDefinition : public UPrimaryDataAsset
{
  GENERATED_BODY()

 public:
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  FText DisplayName;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  EInventoryItemType ItemType = EInventoryItemType::Ingredient;

  // Optional subclass to spawn in the world; AInventoryItemActor when empty.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  TSubclassOf<AInventoryItemActor> WorldClass;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  TObjectPtr<UStaticMesh> WorldMesh;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  FVector WorldScale = FVector(0.06);

  // Optional; falls back to WorldMesh when empty.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  TObjectPtr<UStaticMesh> PreviewMesh;

  // Largest dimension of the miniature in the pouch, in centimetres.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="0.5"))
  float PreviewSize = 3.5f;

  // Applied as the "Color" parameter when Material is empty or exposes it.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  TObjectPtr<UMaterialInterface> Material;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  FLinearColor Tint = FLinearColor::White;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
  int32 MaxStack = 1;

  // Lies where it is thrown until friendly fire sets it off.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
  bool bExplosive = false;

  // Circle only. Empty SummonClass means AAlchemyWall for SurfaceTouch.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Circle", meta=(EditCondition="ItemType==EInventoryItemType::Circle"))
  ECircleSummonMode SummonMode = ECircleSummonMode::SurfaceTouch;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Circle", meta=(EditCondition="ItemType==EInventoryItemType::Circle"))
  TSubclassOf<AActor> SummonClass;

  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Circle", meta=(EditCondition="ItemType==EInventoryItemType::Circle"))
  FVector SummonScale = FVector::OneVector;

  // Size multiplier for fireball summons; 1 matches the finger-snap fireball.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Circle", meta=(ClampMin="0.1", EditCondition="ItemType==EInventoryItemType::Circle"))
  float SummonPower = 1.f;

  // Ingredients used up each time the summon actually spawns.
  UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Circle", meta=(EditCondition="ItemType==EInventoryItemType::Circle"))
  TArray<FInventoryCost> Cost;

  int32 GetStackLimit() const
  {
    return ItemType == EInventoryItemType::Circle ? 1 : FMath::Max(1, MaxStack);
  }

  UStaticMesh* GetPreviewMesh() const { return PreviewMesh ? PreviewMesh.Get() : WorldMesh.Get(); }
};
