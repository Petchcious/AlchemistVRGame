#if WITH_DEV_AUTOMATION_TESTS
#include "SnapBarrage.h"
#include "FinisherWave.h"
#include "FingerSnapGesture.h"
#include "FireSentry.h"
#include "FistWalk.h"
#include "GloveFX.h"
#include "InventoryItemActor.h"
#include "InventoryItemDefinition.h"
#include "IsdkSamplePawnClass.h"
#include "SnapFireball.h"
#include "WallSpike.h"
#include "WaterLeak.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSnapBarrageTest, "Alchemy.Combat.SnapBarrage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSnapBarrageTest::RunTest(const FString&)
{
  // Hand shapes: index, middle, ring, pinky.
  const FVector4 Point(.97, .5, .45, .5), Open(1., 1.05, 1., .9), Fist(.5, .5, .45, .5);
  const auto Hold = [](FPointPose& Pose, const FVector4& F, float Seconds, bool bTracked = true)
  {
    for (float Time = 0.f; Time < Seconds; Time += .0125f) Pose.Update(.0125f, bTracked, F.X, F.Y, F.Z, F.W);
  };
  {
    FPointPose Pose;
    Hold(Pose, Open, .5f);
    TestFalse(TEXT("Open pouch hand is not pointing"), Pose.IsPosed() || Pose.IsPointing());
    Hold(Pose, Fist, .5f);
    TestFalse(TEXT("Walking fist is not pointing"), Pose.IsPosed() || Pose.IsPointing());
    Hold(Pose, FVector4(.97, .95, .5, .5), .5f);
    TestFalse(TEXT("Middle finger ready to snap is not pointing"), Pose.IsPosed());
    Pose.Update(.0125f, true, Point.X, Point.Y, Point.Z, Point.W);
    TestTrue(TEXT("Pouch is held shut from the first frame"), Pose.IsPosed());
    Hold(Pose, Point, .15f);
    TestTrue(TEXT("Pointing"), Pose.IsPointing());
    Hold(Pose, Point, .05f, false);
    TestTrue(TEXT("Short tracking gap keeps the aim"), Pose.IsPointing());
    Hold(Pose, Point, .2f, false);
    TestFalse(TEXT("Lost hand stops the aim"), Pose.IsPointing());
    Hold(Pose, Point, .2f);
    Pose.BlockAfterSnap();
    Hold(Pose, Point, .5f);
    TestFalse(TEXT("Hand left over from a snap does not aim"), Pose.IsPointing());
    FFistWalk Walk;
    for (int32 Frame = 0; Frame < 80; ++Frame) Walk.Update(.0125f, true, Point.X, 0.f, FVector(45, -18, -30), 0.f, false);
    TestFalse(TEXT("Pointing never walks"), Walk.IsWalking());
  }

  UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  const auto AddBox = [World](const FVector& Center, const FVector& Scale)
  {
    auto* Actor = World->SpawnActor<AActor>();
    auto* Box = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Box);
    Box->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->SetWorldTransform(FTransform(FQuat::Identity, Center, Scale));
    Box->RegisterComponent();
    return Actor;
  };
  AddBox(FVector(500, 0, -50), FVector(60, 60, 1));
  auto* Player = World->SpawnActor<AIsdkSamplePawnClass>();
  auto* View = NewObject<UCameraComponent>(Player);
  Player->SetRootComponent(View);
  View->SetWorldLocation(FVector(0, 0, 165));
  View->RegisterComponent();
  auto* Barrage = Player->FindComponentByClass<USnapBarrage>();
  auto* Gloves = Player->FindComponentByClass<UGloveFX>();
  const FVector LeftTip(40, -20, 135), RightTip(40, 20, 135);
  constexpr float Step = .01f;

  const auto Balls = [World]()
  {
    int32 Count = 0;
    for (TActorIterator<ASnapFireball> It(World); It; ++It) ++Count;
    return Count;
  };
  const auto Advance = [&](float Seconds)
  {
    for (float Time = 0.f; Time < Seconds - UE_KINDA_SMALL_NUMBER; Time += Step)
    {
      World->TimeSeconds += Step;
      Player->UpdateBarrage(Step);
      TArray<AActor*> Moving;
      for (TActorIterator<ASnapFireball> It(World); It; ++It) Moving.Add(*It);
      for (TActorIterator<AFinisherWave> It(World); It; ++It) Moving.Add(*It);
      for (AActor* Actor : Moving) if (IsValid(Actor)) Actor->Tick(Step);
    }
  };
  const auto Aim = [&](const FVector& At, float Seconds)
  {
    for (float Time = 0.f; Time < Seconds - UE_KINDA_SMALL_NUMBER; Time += Step)
    {
      Barrage->UpdateHand(0, true, Point, LeftTip - (At - LeftTip).GetSafeNormal() * 8., LeftTip, Step);
      Advance(Step);
    }
  };
  const auto Lower = [&]()
  {
    for (int32 Frame = 0; Frame < 3; ++Frame)
    {
      Barrage->UpdateHand(0, true, Open, LeftTip - FVector(8, 0, 0), LeftTip, Step);
      Advance(Step);
    }
  };
  const auto AddEnemy = [World](const FVector& Where) { return World->SpawnActor<AFireSentry>(Where, FRotator(0, 180, 0)); };
  const auto Finish = [&]()
  {
    Advance(2.f);
    Barrage->Clear();
    // Let the pause after a snap run out.
    for (int32 Hand = 0; Hand < 2; ++Hand) Barrage->UpdateHand(Hand, true, Open, FVector::ZeroVector, LeftTip, .7f);
    for (TActorIterator<AFireSentry> It(World); It; ++It) It->Destroy();
  };

  // One enemy: dwell, stacking, limit, FIFO shots while looking away.
  {
    auto* Enemy = AddEnemy(FVector(600, 0, 135));
    const FVector Beside = Enemy->GetActorLocation() + FVector(0, 48, 0);  // Off the body, inside the cone.
    Aim(Enemy->GetActorLocation() + FVector(0, 90, 0), .4f);
    TestEqual(TEXT("Outside the cone"), Barrage->CountMarks(), 0);
    Lower();
    Aim(Beside, .12f);
    TestEqual(TEXT("No mark before the pose and dwell"), Barrage->CountMarks(), 0);
    Aim(Beside, .12f);
    TestEqual(TEXT("First mark with aim assist"), Barrage->CountMarks(), 1);
    Aim(Beside, .2f);
    TestEqual(TEXT("Stacking waits"), Barrage->CountMarks(), 1);
    Aim(Beside, .2f);
    TestEqual(TEXT("Second mark on the same enemy"), Barrage->CountMarks(), 2);
    Aim(Beside, 2.f);
    TestEqual(TEXT("Five at most"), Barrage->CountMarks(), 5);
    TestFalse(TEXT("Aiming hand cannot snap"), Player->TrySnap(LeftTip, true));
    TestEqual(TEXT("Blocked snap costs nothing"), Barrage->CountMarks(), 5);
    Lower();
    Advance(3.f);
    TestEqual(TEXT("Marks stay with the hand down"), Barrage->CountMarks(), 5);

    // Wet glove.
    auto* Leak = World->SpawnActor<AWaterLeak>(FVector(0, 400, 0), FRotator::ZeroRotator);
    const FVector Stream(0, 400, 130);
    Gloves->UpdateHand(1, true, Stream, Stream, Stream, Step);
    TestFalse(TEXT("Wet snap does not fire"), Player->TrySnap(RightTip, false));
    TestTrue(TEXT("Wet snap keeps the marks"), Barrage->CountMarks() == 5 && Balls() == 0);
    Leak->Destroy();
    for (int32 Frame = 0; Frame < 60; ++Frame) Gloves->UpdateHand(1, true, RightTip, RightTip, RightTip, .1f);

    View->SetWorldRotation(FRotator(0, 180, 0));
    const float Heat = Gloves->GetHeat(1);
    for (int32 Shot = 1; Shot <= 4; ++Shot)
    {
      TestTrue(TEXT("Snap fires at a mark"), Player->TrySnap(RightTip, false));
      TestEqual(TEXT("One mark per snap"), Barrage->CountMarks(), 5 - Shot);
      Advance(.3f);
      TestEqual(TEXT("Hits while looking away"), Enemy->GetStacks(), Shot);
    }
    TestTrue(TEXT("Snaps heat the glove"), Gloves->GetHeat(1) > Heat);
    TestFalse(TEXT("Not down yet"), Enemy->IsDefeated());
    Player->TrySnap(RightTip, false);
    Advance(.5f);
    TestTrue(TEXT("Fifth mark finishes the enemy"), Enemy->IsDefeated());
    TestEqual(TEXT("Queue is empty"), Barrage->CountMarks(), 0);
    View->SetWorldRotation(FRotator::ZeroRotator);
    Finish();
  }

  // Order, reach, cover, pruning and expiry.
  {
    auto* Near = AddEnemy(FVector(500, -250, 135));
    auto* Far = AddEnemy(FVector(1140, 250, 135));
    Aim(Near->GetActorLocation(), .25f);
    Aim(Far->GetActorLocation(), .45f);
    TestEqual(TEXT("Two enemies marked"), Barrage->CountMarks(), 2);
    Lower();
    Far->SetActorLocation(FVector(1100, 330, 135));
    Player->TrySnap(RightTip, false);
    Advance(.3f);
    TestTrue(TEXT("First in, first out"), Near->GetStacks() == 1 && Far->GetStacks() == 0);
    Player->TrySnap(RightTip, false);
    Advance(.6f);
    TestEqual(TEXT("Reaches a distant mark that moved"), Far->GetStacks(), 1);

    Aim(Near->GetActorLocation(), .3f);
    Lower();
    TestEqual(TEXT("Marked again"), Barrage->CountMarks(), 1);
    Near->KnockAway(FVector::ForwardVector);
    Advance(Step);
    TestEqual(TEXT("Defeated enemy loses its mark"), Barrage->CountMarks(), 0);

    AActor* Cover = AddBox(FVector(700, 200, 150), FVector(.2, 6, 3));
    Aim(Far->GetActorLocation(), .6f);
    TestEqual(TEXT("Cover hides targets"), Barrage->CountMarks(), 0);
    Cover->Destroy();
    Aim(Far->GetActorLocation(), .3f);
    TestEqual(TEXT("Visible again"), Barrage->CountMarks(), 1);
    Lower();
    Advance(5.1f);
    TestEqual(TEXT("Marks expire"), Barrage->CountMarks(), 0);

    // The pouch pauses the marks, and taking an item out keeps them.
    Aim(Far->GetActorLocation(), .3f);
    TestEqual(TEXT("Marked before the pouch"), Barrage->CountMarks(), 1);
    Player->bPouchOpen = true;
    Aim(Far->GetActorLocation(), 1.f);
    TestEqual(TEXT("No aiming with the pouch open"), Barrage->CountMarks(), 1);
    Lower();
    Advance(7.f);
    TestEqual(TEXT("Marks wait for the pouch"), Barrage->CountMarks(), 1);
    Player->bPouchOpen = false;
    Advance(4.f);
    TestEqual(TEXT("Full time after the pouch closes"), Barrage->CountMarks(), 1);
    Advance(1.2f);
    TestEqual(TEXT("Marks expire after the pouch"), Barrage->CountMarks(), 0);

    Aim(Far->GetActorLocation(), .3f);
    Player->Health = 0.f;
    Advance(Step);
    TestEqual(TEXT("KO clears the marks"), Barrage->CountMarks(), 0);
    Player->Health = 100.f;
    Lower();
    Finish();
  }

  // Sulfur and spikes: one mark each, and their own explosions.
  auto* Sulfur = LoadObject<UInventoryItemDefinition>(nullptr, TEXT("/Game/Inventory/DA_Sulfur.DA_Sulfur"));
  const auto AddSpike = [&](const FVector& Base) -> AWallSpike*
  {
    FHitResult Touch;
    const FVector Start = Base + FVector(0, -200, 70);
    if (!World->LineTraceSingleByChannel(Touch, Start, Start - FVector(0, 0, 120), ECC_Visibility)) return nullptr;
    auto* Bait = AddEnemy(Base + FVector(0, 0, 135));
    auto* Spike = AWallSpike::CastFrom(*Player, Touch, Start, FVector::RightVector);
    TestFalse(TEXT("Rising spike is no target"), FMarkQueue::IsTarget(Spike));
    if (Spike) Spike->Tick(1.f);
    Bait->Destroy();
    return Spike;
  };
  const auto CastBoth = [&](AInventoryItemActor*& Lump, AWallSpike*& Spike)
  {
    Lump = AInventoryItemActor::SpawnFor(*World, Sulfur, FTransform(FVector(500, -350, 3)), Player);
    Spike = AddSpike(FVector(700, 600, 0));
    FVector Root, Tip;
    if (!TestTrue(TEXT("Lump and solid spike"), Lump && Spike && Spike->GetAxis(Root, Tip))) return false;
    Aim(Lump->GetActorLocation(), 1.f);
    TestEqual(TEXT("One mark per lump"), Barrage->CountMarks(), 1);
    Aim((Root + Tip) * .5, 1.f);
    TestEqual(TEXT("One mark per spike"), Barrage->CountMarks(), 2);
    return true;
  };
  AInventoryItemActor* Lump = nullptr;
  AWallSpike* Spike = nullptr;
  if (CastBoth(Lump, Spike))
  {
    Lower();
    Player->TrySnap(RightTip, false);
    Advance(.4f);
    TestTrue(TEXT("Snap sets off the sulfur first"), !IsValid(Lump) && IsValid(Spike));
    Player->TrySnap(RightTip, false);
    Advance(.5f);
    TestFalse(TEXT("Snap blows up the spike"), IsValid(Spike));
  }
  Finish();

  // Both hands: everything at once.
  if (CastBoth(Lump, Spike))
  {
    auto* First = AddEnemy(FVector(560, 60, 135));
    auto* Second = AddEnemy(FVector(1000, -600, 135));
    Aim(First->GetActorLocation(), .3f);
    Aim(Second->GetActorLocation(), .62f);
    TestEqual(TEXT("Mixed marks"), Barrage->CountMarks(), 5);
    Lower();
    Player->TrySnap(LeftTip, true);
    TestEqual(TEXT("First hand takes one"), Barrage->CountMarks(), 4);
    Advance(.15f);
    TestTrue(TEXT("Second hand in time"), Player->TrySnap(RightTip, false));
    TestEqual(TEXT("Second hand takes all"), Barrage->CountMarks(), 0);
    Advance(1.2f);
    TestTrue(TEXT("Everything blew up"), !IsValid(Lump) && !IsValid(Spike) && First->IsDefeated() && Second->IsDefeated());
    Finish();
  }

  // Outside the window the second hand is another single shot. With nothing left it joins as before.
  {
    auto* Enemy = AddEnemy(FVector(850, 0, 135));
    Aim(Enemy->GetActorLocation(), .9f);
    TestEqual(TEXT("Three marks"), Barrage->CountMarks(), 3);
    Lower();
    Player->TrySnap(LeftTip, true);
    Advance(.2f);
    Player->TrySnap(RightTip, false);
    TestEqual(TEXT("Late second hand takes only one"), Barrage->CountMarks(), 1);
    Advance(.5f);
    TestTrue(TEXT("Two single hits"), Enemy->GetStacks() == 2 && !Enemy->IsDefeated());
    Player->TrySnap(LeftTip, true);
    Advance(.05f);
    const int32 Flying = Balls();
    Player->TrySnap(RightTip, false);
    TestEqual(TEXT("Last mark joins both hands in one shot"), Balls(), Flying);
    Advance(.8f);
    TestTrue(TEXT("Joined shot finishes"), Enemy->IsDefeated());
    Finish();
  }

  // Without marks a snap follows the gaze, as always.
  {
    auto* Enemy = AddEnemy(FVector(600, 0, 165));
    TestTrue(TEXT("Plain snap"), Player->TrySnap(RightTip, false));
    Advance(.5f);
    TestEqual(TEXT("Plain snap hits"), Enemy->GetStacks(), 1);
    Finish();
  }

  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
