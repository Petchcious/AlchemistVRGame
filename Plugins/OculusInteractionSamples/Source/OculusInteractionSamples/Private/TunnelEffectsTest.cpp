#if WITH_DEV_AUTOMATION_TESTS
#include "FinisherWave.h"
#include "FireSentry.h"
#include "GloveFX.h"
#include "InventoryItemActor.h"
#include "InventoryItemDefinition.h"
#include "IsdkSamplePawnClass.h"
#include "SnapFireball.h"
#include "ThrowTracker.h"
#include "TunnelMood.h"
#include "WaterLeak.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThrowTest, "Alchemy.Inventory.Throw",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThrowTest::RunTest(const FString&)
{
  for (const float Rate : {36.f, 72.f, 120.f})
  {
    const float Step = 1.f / Rate;
    FThrowTracker Still, Fast, Mad;
    FVector Hand = FVector::ZeroVector;
    for (int32 Frame = 0; Frame < 20; ++Frame)
    {
      Still.Add(FVector(20. * Frame * Step, 0, 0), Step);
      Mad.Add(FVector(9000. * Frame * Step, 0, 0), Step);
      // Peak of 400 cm/s, already braking when the fingers open.
      Hand += FVector(Frame >= 17 ? 250. : 400., 0, 100.) * Step;
      Fast.Add(Hand, Step);
    }
    TestTrue(TEXT("Placing gently is not a throw"), Still.Release().Size() < FThrowTracker::MinSpeed);
    TestTrue(TEXT("Throw keeps the peak speed"), Fast.Release().X > 430. && Fast.Release().X < 530. && Fast.Release().Z > 0.);
    TestTrue(TEXT("Tracking jumps are capped"), Mad.Release().Size() <= FThrowTracker::MaxSpeed + 1.);
  }
  TestTrue(TEXT("Empty tracker"), FThrowTracker().Release().IsZero());
  return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunnelEffectsTest, "Alchemy.Tunnel.Effects",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunnelEffectsTest::RunTest(const FString&)
{
  UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  const auto AddSlab = [World](const FVector& Center)
  {
    auto* Actor = World->SpawnActor<AActor>();
    auto* Slab = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Slab);
    Slab->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Slab->SetCollisionProfileName(TEXT("BlockAll"));
    Slab->SetWorldTransform(FTransform(FQuat::Identity, Center, FVector(60, 20, 1)));
    Slab->RegisterComponent();
  };
  AddSlab(FVector(1000, 0, -50));
  AddSlab(FVector(1000, 0, 690));
  auto* Player = World->SpawnActor<AIsdkSamplePawnClass>();
  auto* View = NewObject<UCameraComponent>(Player);
  Player->SetRootComponent(View);
  View->SetWorldLocation(FVector(0, 0, 165));
  View->RegisterComponent();
  const auto CountBalls = [World]()
  {
    int32 Total = 0;
    for (TActorIterator<ASnapFireball> It(World); It; ++It) ++Total;
    return Total;
  };
  const auto Advance = [World](float Seconds)
  {
    for (float Time = 0.f; Time < Seconds; Time += .02f)
    {
      TArray<AActor*> Moving;
      for (TActorIterator<ASnapFireball> It(World); It; ++It) Moving.Add(*It);
      for (TActorIterator<AFinisherWave> It(World); It; ++It) Moving.Add(*It);
      for (AActor* Actor : Moving)
      {
        if (IsValid(Actor)) Actor->Tick(.02f);
      }
    }
  };

  // Lantern and mood first, so the explosions below can shake them.
  auto* Lantern = World->SpawnActor<APointLight>(FVector(600, 200, 300), FRotator::ZeroRotator);
  Lantern->PointLightComponent->SetMobility(EComponentMobility::Movable);
  Lantern->PointLightComponent->SetIntensity(10.f);
  Lantern->Tags.Add(TEXT("FMATunnel"));
  auto* Mood = World->SpawnActor<ATunnelMood>();
  if (!Mood->HasActorBegunPlay()) Mood->DispatchBeginPlay();
  TestEqual(TEXT("Quiet at first"), Mood->CountShakingLamps(), 0);

  auto* Sulfur = LoadObject<UInventoryItemDefinition>(nullptr, TEXT("/Game/Inventory/DA_Sulfur.DA_Sulfur"));
  if (TestNotNull(TEXT("Sulfur"), Sulfur) && TestTrue(TEXT("Sulfur is explosive"), Sulfur->bExplosive))
  {
    const FVector Spot(600, 0, 3);
    auto* Lump = AInventoryItemActor::SpawnFor(*World, Sulfur, FTransform(Spot), Player);
    auto* Second = AInventoryItemActor::SpawnFor(*World, Sulfur, FTransform(FVector(900, 0, 3)), Player);
    auto* Far = AInventoryItemActor::SpawnFor(*World, Sulfur, FTransform(FVector(2600, 0, 3)), Player);
    auto* Held = AInventoryItemActor::SpawnFor(*World, Sulfur, FTransform(FVector(620, 0, 3)), Player);
    Held->SetHeld(true);
    TArray<AFireSentry*> Group;
    for (const FVector& Place : {FVector(500, 220, 135), FVector(500, -220, 135), FVector(760, 180, 135)})
    {
      Group.Add(World->SpawnActor<AFireSentry>(Place, FRotator::ZeroRotator));
    }
    // Looking near the lump is enough.
    View->SetWorldRotation((Spot + FVector(0, 30, 12) - View->GetComponentLocation()).Rotation());
    TestTrue(TEXT("Dry snap fires"), Player->TrySnap(FVector(30, 15, 140), false));
    Advance(.12f);
    TestTrue(TEXT("Nothing explodes before impact"), IsValid(Lump) && !Group[0]->IsDefeated());
    Advance(1.4f);
    TestFalse(TEXT("Lump is spent"), IsValid(Lump));
    TestFalse(TEXT("Neighbour chains"), IsValid(Second));
    TestTrue(TEXT("Distant lump stays"), IsValid(Far));
    TestTrue(TEXT("Lump in the hand stays"), IsValid(Held));
    for (AFireSentry* Enemy : Group)
    {
      TestTrue(TEXT("Whole group is knocked away"), Enemy->IsDefeated());
    }
    TestEqual(TEXT("Chain cleans up"), CountBalls(), 0);
    TestTrue(TEXT("Lantern shakes"), Mood->CountShakingLamps() > 0);
    const auto Settle = [&](float& Lowest, int32& Dips)
    {
      Lowest = 10.f;
      Dips = 0;
      bool bDim = false;
      for (int32 Frame = 0; Frame < 200; ++Frame)
      {
        World->TimeSeconds += .02;
        Mood->Tick(.02f);
        const float Now = Lantern->PointLightComponent->Intensity;
        Dips += !bDim && Now < 5.f;
        bDim = Now < (bDim ? 6.f : 5.f);
        // The blast itself hides the first second.
        if (Frame > 60) Lowest = FMath::Min(Lowest, Now);
        if (Frame == 60) TestTrue(TEXT("Dust falls"), Mood->CountDust() > 0);
      }
    };
    float Lowest;
    int32 Dips;
    Settle(Lowest, Dips);
    TestTrue(TEXT("Lantern clearly dims after the blast light is gone"), Lowest > .5f && Lowest < 4.f);
    TestTrue(TEXT("Lantern flickers, but below three times per second"), Dips >= 3 && Dips <= 11);
    TestEqual(TEXT("Lantern recovers"), Mood->CountShakingLamps(), 0);
    TestTrue(TEXT("Lantern back in place"), Lantern->GetActorLocation().Equals(FVector(600, 200, 300), .1) &&
        FMath::IsNearlyEqual(Lantern->PointLightComponent->Intensity, 10.f, .01f));
  }

  // Spikes that catch fire from a neighbour count as a big explosion too.
  FHitResult Chain;
  Chain.ImpactPoint = FVector(600, 0, 60);
  Chain.ImpactNormal = FVector::UpVector;
  ASnapFireball::PlayExplosion(*Player, Chain);
  TestTrue(TEXT("Spike chain shakes the lantern"), Mood->CountShakingLamps() > 0);

  // Wet gloves.
  auto* Leak = World->SpawnActor<AWaterLeak>(FVector(100, 300, 0), FRotator::ZeroRotator);
  auto* DripAudio = Leak->FindComponentByClass<UAudioComponent>();
  TestTrue(TEXT("Water remains silent"),DripAudio && !DripAudio->Sound && !DripAudio->IsActive());
  auto* Gloves = Player->FindComponentByClass<UGloveFX>();
  const FVector Dry(40, 20, 120), Stream(100, 305, 130);
  const auto Hold = [&](int32 Hand, const FVector& Where, float Seconds, double Shake = 0.)
  {
    int32 Frame = 0;
    for (float Time = 0.f; Time < Seconds; Time += .02f, ++Frame)
    {
      const FVector Point = Where + FVector(0, (Frame & 1) ? Shake : 0., 0);
      Gloves->UpdateHand(Hand, true, Point, Point, Point, .02f);
    }
  };
  TestTrue(TEXT("Puddle wets"), Leak->IsInWater(FVector(140, 320, 4)));
  TestFalse(TEXT("Air above the puddle is dry"), Leak->IsInWater(FVector(140, 320, 60)));
  Hold(0, Stream, .1f);
  Hold(1, Dry, .1f);
  const int32 Before = CountBalls();
  TestFalse(TEXT("Wet glove only clicks"), Player->TrySnap(Dry, true));
  TestEqual(TEXT("No fire from a wet glove"), CountBalls(), Before);
  TestTrue(TEXT("Other hand still fires"), Player->TrySnap(Dry, false));
  Hold(0, Dry, 2.8f);
  TestTrue(TEXT("Still wet after 2.8 s"), Gloves->GetWet(0) > 0.f);
  Hold(0, Dry, 1.f);
  TestTrue(TEXT("Dry after waiting"), Gloves->GetWet(0) == 0.f && Player->TrySnap(Dry, true));
  Hold(0, Stream, .1f);
  Hold(0, Dry, 1.1f, 8.);
  TestEqual(TEXT("Shaking dries sooner"), Gloves->GetWet(0), 0.f);

  // Heat.
  Hold(1, Dry, 9.f);
  TestEqual(TEXT("Cools down"), Gloves->GetHeat(1), 0.f);
  for (int32 Count = 0; Count < 6; ++Count) Player->TrySnap(Dry, false);
  TestEqual(TEXT("Heat has a limit"), Gloves->GetHeat(1), 1.f);
  Hold(1, Dry, .5f);
  TestTrue(TEXT("Hot fingertips smoke"), Gloves->CountPuffs() > 0);
  Hold(1, Stream, .05f);
  TestEqual(TEXT("Water cools at once"), Gloves->GetHeat(1), 0.f);

  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
