#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyWall.h"
#include "SnapFireball.h"
#include "IsdkSamplePawnClass.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraComponent.h"
#include "FireSentry.h"
#include "HandCover.h"
#include "FingerSnapGesture.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSnapWallTest, "Alchemy.Snap.WallImpact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSnapWallTest::RunTest(const FString&)
{
  FFingerSnapGesture Gesture;
  TestFalse(TEXT("Near contact arms"), Gesture.Update(.014f,.29f,1.04f));
  Gesture.Missing(.11f);
  TestTrue(TEXT("Release after brief occlusion"), Gesture.Update(.014f,.44f,.82f));
  TestFalse(TEXT("No repeat"), Gesture.Update(.014f,.5f,.5f));
  Gesture = {};
  Gesture.Update(.014f,.18f,1.1f);
  Gesture.Missing(.22f);
  TestFalse(TEXT("Stale pose discarded"), Gesture.Update(.014f,.5f,.6f));
  Gesture.Update(.014f,.2f,1.f);
  TestFalse(TEXT("Opening fingers is not a snap"), Gesture.Update(.014f,.5f,1.1f));
  UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
  if (!TestNotNull(TEXT("Test world"), World))
  {
    return false;
  }
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  for (float Yaw : {0.f, 47.f, -112.f, 180.f})
  {
    const FVector Facing = FRotator(0, Yaw, 0).Vector();
    for (float Pitch : {0.f, -55.f, -90.f})
    {
      const FQuat View = FRotator(Pitch, Yaw, 0).Quaternion();
      const FQuat WallPose = AAlchemyWall::PlacementRotation(FVector(.2,0,1).GetSafeNormal(), View);
      TestTrue(TEXT("Wide face toward player"), WallPose.GetRightVector().Equals(-Facing, .001));
      TestTrue(TEXT("Upright on slope"), WallPose.GetUpVector().Equals(FVector::UpVector, .001));
      const FQuat Extension = AAlchemyWall::PlacementRotation(Facing, View);
      TestTrue(TEXT("Wall chain grows outward"), Extension.GetUpVector().Equals(Facing, .001));
      const FVector Eye(0,0,165);
      const FVector Torso = Facing * 16.;
      const FTransform Close(WallPose, Facing * 3., FVector(1,4,1));
      const FVector Safe = AAlchemyWall::ClearPlayer(Close, Eye, Torso);
      TestTrue(TEXT("Scaled wall clears torso"), FVector::DotProduct(Safe - Torso, Facing) >= 74.99);
      const FTransform Far(WallPose, Facing * 85.);
      TestTrue(TEXT("Safe touches stay anchored"), AAlchemyWall::ClearPlayer(Far, Eye, Torso).Equals(Far.GetLocation()));
      const FVector Chain = AAlchemyWall::ClearPlayer(FTransform(Extension, Eye), Eye, Torso);
      TestTrue(TEXT("Chain shifts sideways"), FMath::Abs(FVector::DotProduct(Chain - Eye, Extension.GetForwardVector())) >= 43.99);
    }
  }
  for (const bool bFloor : {true, false})
  {
    const FVector Base(0, bFloor ? 0 : 600, 0);
    const FRotator Rotation(bFloor ? 0 : 90, 0, 0);
    auto* Wall = World->SpawnActor<AAlchemyWall>(Base, Rotation);
    Wall->Tick(.4f);
    const FVector Center = Base + Wall->GetActorUpVector() * 60.;
    const FVector Axis = bFloor ? Wall->GetActorRightVector() : Wall->GetActorForwardVector();
    const FVector Start = Center - Axis * 150.;
    FHitResult Block;
    TestTrue(TEXT("Walking into raised wall is blocked"), AAlchemyWall::SweepWalk(
        *World, Start, Center, 30.f, FCollisionQueryParams(), Block));
    TestFalse(TEXT("Player can escape overlapping cover"), AAlchemyWall::SweepWalk(
        *World, Center, Start, 30.f, FCollisionQueryParams(), Block));
    const FVector Finger = Center + Axis * 20.;
    const FVector Held = Finger + HandCover::Correction(*World, FCollisionQueryParams(), Start, Finger, 1.6f);
    TestTrue(TEXT("Finger remains on near side"), FVector::DotProduct(Held - Center, Axis) < -12.);
    TestTrue(TEXT("Retraction clears correction"), HandCover::Correction(*World,
        FCollisionQueryParams(), Start, Center - Axis * 35., 1.6f).IsNearlyZero());
    for (const bool bSnap : {false, true})
    {
      auto* Shot = World->SpawnActor<ASnapFireball>(Start, Axis.Rotation());
      if (bSnap)
      {
        Shot->EnableSnapArc();
      }
      Shot->Tick(.15f);
      TestTrue(TEXT("Sweep hit"), Shot->IsActorBeingDestroyed());
      TestEqual(TEXT("Only snap shatters"), Wall->IsActorBeingDestroyed(), bSnap);
    }
    TestFalse(TEXT("Clear for next shot"), World->LineTraceTestByChannel(Start, Center, ECC_Visibility));
  }
  int32 Pieces = 0;
  for (TActorIterator<AActor> It(World); It; ++It)
  {
    TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
    for (auto* Mesh : Meshes)
    {
      if (Mesh->IsSimulatingPhysics())
      {
        ++Pieces;
      }
    }
  }
  TestEqual(TEXT("Two debris bursts"), Pieces, 40);
  auto* Platform = World->SpawnActor<AAlchemyWall>(FVector(0,2300,0), FRotator::ZeroRotator);
  Platform->SetActorScale3D(FVector(1,4,.18));
  Platform->MarkPlatform();
  Platform->Tick(.4f);
  for (bool bEnemy : {true, false})
  {
    auto* Bolt = World->SpawnActor<ASnapFireball>(FVector(0,2100,16), FRotator(0,90,0));
    if (bEnemy)
    {
      Bolt->SetHostile();
    }
    else
    {
      Bolt->EnableSnapArc();
    }
    Bolt->Tick(.5f);
    TestTrue(TEXT("Platform hit"), Bolt->IsActorBeingDestroyed());
    TestEqual(TEXT("Platform detonates only for friendly fire"), Platform->IsActorBeingDestroyed(), !bEnemy);
  }
  int32 RockCount = 0;
  int32 Sheets = 0;
  for (TActorIterator<AActor> It(World); It; ++It)
  {
    TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
    for (auto* Mesh : Meshes)
    {
      if (Mesh->GetComponentLocation().Y > 2000.)
      {
        Mesh->IsSimulatingPhysics() ? ++RockCount : ++Sheets;
      }
    }
  }
  TestEqual(TEXT("Platform rocks"), RockCount, 40);
  TestEqual(TEXT("Crossed eruption sheets"), Sheets, 2);
  auto* Player = World->SpawnActor<AIsdkSamplePawnClass>();
  auto* Target = NewObject<UCapsuleComponent>(Player);
  Player->SetRootComponent(Target);
  Target->SetCapsuleSize(19.f, 65.f);
  Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
  Target->SetCollisionResponseToAllChannels(ECR_Block);
  Target->SetWorldLocation(FVector(0,1500,100));
  Target->RegisterComponent();
  auto* View = NewObject<UCameraComponent>(Player);
  View->SetupAttachment(Target);
  View->SetRelativeLocation(FVector(0,0,35));
  View->RegisterComponent();
  const FVector InitialEye = View->GetComponentLocation();
  Player->VRHeightOffset(15.f);
  Player->VRHeightOffset(15.f);
  TestTrue(TEXT("Height offset is absolute"), View->GetComponentLocation().Equals(InitialEye + FVector(0,0,15)));
  Player->VRHeightOffset(-90.f);
  TestTrue(TEXT("Height lower bound"), View->GetComponentLocation().Equals(InitialEye - FVector(0,0,60)));
  Player->VRHeightOffset(90.f);
  TestTrue(TEXT("Height upper bound"), View->GetComponentLocation().Equals(InitialEye + FVector(0,0,60)));
  Player->VRHeightOffset(0.f);
  TestTrue(TEXT("Height reset"), View->GetComponentLocation().Equals(InitialEye));
  auto* Cover = World->SpawnActor<AAlchemyWall>(FVector(0,1200,0), FRotator::ZeroRotator);
  Cover->Tick(.4f);
  const FVector Muzzle(0,900,100);
  auto* Enemy = World->SpawnActor<AFireSentry>(Muzzle, FRotator::ZeroRotator);
  auto Shoot = [&]()
  {
    FActorSpawnParameters Params;
    Params.Owner = Enemy;
    auto* Ball = World->SpawnActor<ASnapFireball>(Muzzle, FRotator(0,90,0), Params);
    Ball->SetHostile();
    Ball->Tick(1.6f);
    TestTrue(TEXT("Hostile shot consumed"), Ball->IsActorBeingDestroyed());
  };
  Shoot();
  TestFalse(TEXT("Enemy cannot break cover"), Cover->IsActorBeingDestroyed());
  TestEqual(TEXT("Cover prevents damage"), Player->Health, 100.f);
  Cover->Destroy();
  Shoot();
  TestEqual(TEXT("Direct hit damages once"), Player->Health, 80.f);
  for (int32 Index = 0; Index < 5; ++Index)
  {
    Shoot();
  }
  TestEqual(TEXT("Health cannot go negative"), Player->Health, 0.f);
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
