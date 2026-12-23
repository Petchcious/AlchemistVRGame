#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyBreak.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "InventoryComponent.h"
#include "InventoryItemDefinition.h"
#include "IsdkSamplePawnClass.h"
#include "WallSpike.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRingTest, "Alchemy.Inventory.Rings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRingTest::RunTest(const FString&)
{
  UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  auto* Ground = World->SpawnActor<AActor>();
  auto* Floor = NewObject<UStaticMeshComponent>(Ground);
  Ground->SetRootComponent(Floor);
  Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
  Floor->SetCollisionProfileName(TEXT("BlockAll"));
  Floor->SetWorldTransform(FTransform(FQuat::Identity, FVector(600, 0, -50), FVector(20, 10, 1)));
  Floor->RegisterComponent();
  auto* Player = World->SpawnActor<AIsdkSamplePawnClass>();
  auto* View = NewObject<UCameraComponent>(Player);
  Player->SetRootComponent(View);
  View->SetWorldLocation(FVector(0, 0, 165));
  View->RegisterComponent();
  auto* Bag = Player->FindComponentByClass<UInventoryComponent>();
  const auto Ring = [](const TCHAR* Name)
  {
    return LoadObject<UInventoryItemDefinition>(nullptr, *FString::Printf(TEXT("/Game/Inventory/DA_Ring%s.DA_Ring%s"), Name, Name));
  };
  const auto Count = [World](UClass* Class)
  {
    int32 Total = 0;
    for (TActorIterator<AActor> It(World, Class); It; ++It) ++Total;
    return Total;
  };
  const auto Cast = [&](const FVector& Touch)
  {
    const FVector Clap(30, 0, 120), Idle(20, 60, 110);
    Player->UpdateAlchemyHands({Clap, Clap}, {Clap, Clap}, {Clap, Clap});
    Player->UpdateAlchemyHands({Idle, Touch}, {Idle, Touch}, {Idle, Touch});
  };
  const FVector Spot(90, 0, -1);
  TestEqual(TEXT("Room for three rings and sulfur"), Bag->GetSlots(EInventoryPocket::Pouch).Num(), 4);
  Cast(Spot);
  TestEqual(TEXT("No ring, no wall"), Count(AAlchemyWall::StaticClass()), 0);

  auto* Create = Ring(TEXT("Create"));
  auto* Destroy = Ring(TEXT("Destroy"));
  auto* Attack = Ring(TEXT("Attack"));
  if (TestNotNull(TEXT("Create ring"), Create) && TestNotNull(TEXT("Destroy ring"), Destroy) &&
      TestNotNull(TEXT("Attack ring"), Attack))
  {
    auto* Enemy = World->SpawnActor<AFireSentry>(FVector(600, 0, 135), FRotator::ZeroRotator);
    Bag->EquipCircle(Create);
    Cast(Spot);
    TestEqual(TEXT("Create raises a wall even with an enemy ahead"), Count(AAlchemyWall::StaticClass()), 1);
    TestEqual(TEXT("Create never attacks"), Count(AWallSpike::StaticClass()), 0);
    AAlchemyWall* Wall = *TActorIterator<AAlchemyWall>(World);
    if (TestNotNull(TEXT("Wall"), Wall))
    {
      Wall->Tick(.4f);
      FHitResult Face;
      World->LineTraceSingleByChannel(Face, FVector(0, 0, 110), FVector(300, 0, 110), ECC_Visibility,
          FCollisionQueryParams(NAME_None, false, Player));
      TestTrue(TEXT("Hand can reach the wall"), Face.GetActor() == Wall);
      const FVector Touch = Face.ImpactPoint + FVector(2, 0, 0);
      Bag->EquipCircle(Attack);
      Cast(Touch);
      TestFalse(TEXT("Attack ring keeps the wall"), Wall->IsActorBeingDestroyed());
      Bag->EquipCircle(Destroy);
      Player->UpdateAlchemyHands({FVector(20, 60, 110), Touch}, {FVector(20, 60, 110), Touch}, {FVector(20, 60, 110), Touch});
      Cast(Touch);
      TestTrue(TEXT("Destroy shatters the wall in the hand"), Wall->IsActorBeingDestroyed());
      TestEqual(TEXT("Breaking adds no wall"), Count(AAlchemyWall::StaticClass()), 0);
    }
    const int32 Before = Count(AAlchemyBreak::StaticClass());
    Cast(Spot);
    TestEqual(TEXT("Scenery shows the effect"), Count(AAlchemyBreak::StaticClass()), Before + 1);
    TestTrue(TEXT("Scenery survives"), IsValid(Ground) && Floor->IsQueryCollisionEnabled());
    TestFalse(TEXT("Enemy untouched so far"), Enemy->IsDefeated());

    Bag->EquipCircle(Attack);
    Cast(Spot);
    AWallSpike* Spike = *TActorIterator<AWallSpike>(World);
    if (TestNotNull(TEXT("Attack sends spikes"), Spike))
    {
      Spike->Tick(.6f);
      Spike->Tick(.4f);
      TestTrue(TEXT("Spikes hit the enemy"), Enemy->IsDefeated());
      Spike->Tick(1.f);
      Cast(Spot);
      TestEqual(TEXT("No target: no wall instead"), Count(AAlchemyWall::StaticClass()), 0);
      FHitResult Tip(Spike, Spike->FindComponentByClass<UStaticMeshComponent>(), Spike->GetActorLocation(), FVector::UpVector);
      AAlchemyBreak::Break(*Player, Tip);
      TestTrue(TEXT("Destroy also breaks spikes"), Spike->IsActorBeingDestroyed());
    }
  }
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
