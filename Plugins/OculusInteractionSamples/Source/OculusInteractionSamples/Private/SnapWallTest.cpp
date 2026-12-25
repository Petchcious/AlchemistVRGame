#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyWall.h"
#include "SnapFireball.h"
#include "SnapBolt.h"
#include "GroundFire.h"
#include "BigBlast.h"
#include "Camera/CameraTypes.h"
#include "IsdkSamplePawnClass.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Camera/CameraComponent.h"
#include "FireSentry.h"
#include "FinisherWave.h"
#include "Components/PointLightComponent.h"
#include "Materials/Material.h"
#include "VRMannequin.h"
#include "HandCover.h"
#include "FingerSnapGesture.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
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
        if (Mesh->IsSimulatingPhysics()) ++RockCount;
        else if (Mesh->GetMaterial(0) && Mesh->GetMaterial(0)->GetMaterial()->GetFName() == TEXT("M_PlatformPillar")) ++Sheets;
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
  auto* Dummy = World->SpawnActor<AFireSentry>(FVector(0,3400,140), FRotator::ZeroRotator);
  auto FireAt = [&](bool bSnap, float X)
  {
    auto* Ball = World->SpawnActor<ASnapFireball>(FVector(X,3000,140), FRotator(0,90,0));
    if (bSnap)
    {
      Ball->EnableSnapArc();
    }
    Ball->Tick(.5f);
    return Ball;
  };
  FireAt(false,0);
  auto* Light = Dummy->FindComponentByClass<UPointLightComponent>();
  TestTrue(TEXT("Impact lights Manny"), Light && Light->IsVisible());
  TestNotNull(TEXT("Fire on hit"), Dummy->FindComponentByClass<UMaterialBillboardComponent>());
  Dummy->SetOwner(Player);
  auto* LiveManny = Dummy->FindComponentByClass<UVRMannequin>();
  Dummy->Tick(.02f);
  const FVector HandStart = LiveManny->GetSocketLocation(TEXT("hand_l"));
  Dummy->Tick(.13f);
  TestTrue(TEXT("Burning arm moves"), FVector::Dist(HandStart, LiveManny->GetSocketLocation(TEXT("hand_l"))) > 5.);
  Dummy->Tick(1.7f);
  TestFalse(TEXT("Light fades"), Light && Light->IsVisible());
  TestNull(TEXT("Flames expire"), Dummy->FindComponentByClass<UMaterialBillboardComponent>());
  TestEqual(TEXT("Palm fire cannot charge"), Dummy->GetStacks(), 0);
  int32 LastLook = INDEX_NONE;
  for (int32 Count = 1; Count <= 4; ++Count)
  {
    FireAt(true,0);
    TestEqual(TEXT("One stack per hit"), Dummy->GetStacks(), Count);
    int32 Fires = 0;
    for (TActorIterator<AGroundFire> It(World); It; ++It)
    {
      ++Fires;
      TestNotEqual(TEXT("A new look every time"), It->GetLook(), LastLook);
      LastLook = It->GetLook();
      TestTrue(TEXT("Fire starts at the feet"), FVector::Dist(It->GetActorLocation(),
          Dummy->GetActorLocation() - FVector::UpVector * 135.) < 1.);
      It->Tick(.2f);
      TInlineComponentArray<UStaticMeshComponent*> FlameParts(*It);
      for (auto* Sheet : FlameParts)
      {
        const FBox Bounds = Sheet->Bounds.GetBox();
        TestFalse(TEXT("Fire does not block shots"), Sheet->IsCollisionEnabled());
        if (Sheet->IsVisible())
        {
          TestTrue(TEXT("Flames stand on the floor"), FMath::Abs(Bounds.Min.Z - It->GetActorLocation().Z) < 2.);
          TestTrue(TEXT("Smaller than the finisher"), Bounds.GetSize().Z < 600.);
        }
      }
      auto* FireGlow = It->FindComponentByClass<UPointLightComponent>();
      TestTrue(TEXT("Lights the floor, less than the finisher"),
          FireGlow && FireGlow->Intensity > 5400.f && FireGlow->Intensity < 42000.f);
    }
    TestEqual(TEXT("Quick hits share one fire"), Fires, 1);
  }
  FireAt(true,200);
  TestEqual(TEXT("Miss keeps charge"), Dummy->GetStacks(), 4);
  auto* Final = FireAt(true,0);
  TestTrue(TEXT("Fifth hit defeats enemy"), Dummy->IsDefeated());
  auto* Doll = Dummy->FindComponentByClass<USkeletalMeshComponent>();
  TestTrue(TEXT("No early physics"), Doll && !Doll->IsSimulatingPhysics(TEXT("pelvis")));
  TestTrue(TEXT("Impact before eruption"), Final->IsHidden() && !Final->IsActorBeingDestroyed());
  TestFalse(TEXT("No early wave"), !!TActorIterator<AFinisherWave>(World));
  auto* Arena = World->SpawnActor<AActor>();
  auto* Surface = NewObject<UStaticMeshComponent>(Arena);
  Arena->SetRootComponent(Surface);
  Surface->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
  Surface->SetCollisionProfileName(TEXT("BlockAll"));
  Surface->SetWorldScale3D(FVector(11,11,1));
  Surface->SetWorldLocation(FVector(0,3400,-50));
  Surface->RegisterComponent();
  auto* NearEnemy = World->SpawnActor<AFireSentry>(FVector(220,3400,135), FRotator::ZeroRotator);
  auto* EdgeEnemy = World->SpawnActor<AFireSentry>(FVector(-475,3400,135), FRotator::ZeroRotator);
  auto* FarEnemy = World->SpawnActor<AFireSentry>(FVector(610,3400,135), FRotator::ZeroRotator);
  int32 Bigs = 0;
  for (TActorIterator<ABigBlast> It(World); It; ++It)
  {
    ++Bigs;
    auto* Flare = It->FindComponentByClass<UPointLightComponent>();
    TestTrue(TEXT("Dark before the flash"), Flare && Flare->Intensity < 1.f);
    It->Tick(ABigBlast::WindUp + .05f);
    TestTrue(TEXT("Flash outshines everything else"), Flare->Intensity > 80000.f);
    TInlineComponentArray<UStaticMeshComponent*> Layers(*It);
    for (auto* Layer : Layers) TestFalse(TEXT("Flash does not block shots"), Layer->IsCollisionEnabled());
    TestNull(TEXT("No second flash right after the first"), ABigBlast::Raise(*World, FVector(0,3400,120), false, .1f));
    It->Tick(1.f);
    TestTrue(TEXT("White-out gives way to steady fire"), Flare->Intensity > 12000.f && Flare->Intensity < 30000.f);
    float Last = Flare->Intensity, Jump = 0.f, Dimmest = Last;
    for (float Time = 1.05f; Time < ABigBlast::PillarAt + .9f; Time += .05f)
    {
      It->Tick(.05f);
      Jump = FMath::Max(Jump, FMath::Abs(Flare->Intensity - Last));
      Last = Flare->Intensity;
      Dimmest = FMath::Min(Dimmest, Last);
    }
    TestTrue(TEXT("Fire never dies before the column"), Dimmest > 12000.f);
    TestTrue(TEXT("Column swells without a second flash"), Jump < 3000.f && Last < 35000.f);
    TInlineComponentArray<UStaticMeshComponent*> Banks(*It);
    TestEqual(TEXT("Smoke curls up around it"), Banks.Num(), 2 + ABigBlast::SmokeBanks);
    for (auto* Bank : Banks) TestFalse(TEXT("Smoke does not block shots"), Bank->IsCollisionEnabled());
    It->Tick(ABigBlast::FireSeconds - ABigBlast::PillarAt - .8f);
    TestTrue(TEXT("Fire goes out"), Flare->Intensity < 1.f);
  }
  TestEqual(TEXT("One big blast per finisher"), Bigs, 1);
  {
    auto* Shake = NewObject<UBlastShake>();
    FMinimalViewInfo Frame;
    Shake->ModifyCamera(.011f, Frame);
    TestTrue(TEXT("View is still without a blast"), Frame.Location.IsZero() && Frame.Rotation.IsZero());
    Shake->Start(1.f);
    double Most = 0.;
    for (float Time = 0.f; Time < UBlastShake::Seconds + .05f; Time += .011f)
    {
      Frame = {};
      Shake->ModifyCamera(.011f, Frame);
      Most = FMath::Max(Most, Frame.Location.Size());
    }
    TestTrue(TEXT("Shake is felt but stays small"), Most > 1. && Most <= UBlastShake::MaxShift);
    TestTrue(TEXT("Shake ends where it began"), Frame.Location.IsZero() && Frame.Rotation.IsZero());
  }
  TestFalse(TEXT("Doll waits for the flash"), Doll && Doll->IsSimulatingPhysics(TEXT("pelvis")));
  Final->Tick(ABigBlast::WindUp + .02f);
  int32 Waves = 0;
  for (TActorIterator<AFinisherWave> It(World); It; ++It)
  {
    ++Waves;
    TestTrue(TEXT("Ring on floor"), FMath::Abs(It->GetActorLocation().Z - 1.5) < .1);
    It->Tick(.35f);
    TestTrue(TEXT("Near enemy tumbles out"), NearEnemy->IsDefeated() &&
        NearEnemy->FindComponentByClass<USkeletalMeshComponent>()->GetPhysicsLinearVelocity(TEXT("pelvis")).X > 300.);
    TestFalse(TEXT("Outer enemy waits for front"), EdgeEnemy->IsDefeated());
    TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
    int32 Chips = 0, Puffs = 0;
    for (auto* Mesh : Parts)
    {
      TestFalse(TEXT("Cosmetic only"), Mesh->IsQueryCollisionEnabled());
      const FVector Offset = Mesh->GetComponentLocation() - It->GetActorLocation();
      if (Mesh->IsSimulatingPhysics())
      {
        const FVector Velocity = Mesh->GetPhysicsLinearVelocity();
        TestTrue(TEXT("Up and outward"), Velocity.Z > 0 && FVector::DotProduct(Offset.GetSafeNormal2D(),Velocity)>0.);
        ++Chips;
      }
      else if (Offset.Size2D() > 200.) ++Puffs;
    }
    TestEqual(TEXT("Radial debris"), Chips, 24);
    TestEqual(TEXT("Expanding dust"), Puffs, 12);
    It->Tick(1.4f);
    TestTrue(TEXT("Edge reached on long frame"), EdgeEnemy->IsDefeated());
    TestFalse(TEXT("Outside wave survives"), FarEnemy->IsDefeated());
    TestFalse(TEXT("Finished dust stops ticking"), It->IsActorTickEnabled());
  }
  TestEqual(TEXT("One wave per finisher"), Waves, 1);
  TestTrue(TEXT("Pelvis simulates after blast"), Doll && Doll->IsSimulatingPhysics(TEXT("pelvis")));
  TestTrue(TEXT("Blast launches away and up"), Doll && Doll->GetPhysicsLinearVelocity(TEXT("pelvis")).Y > 300.
      && Doll->GetPhysicsLinearVelocity(TEXT("pelvis")).Z > 200.);
  TestTrue(TEXT("Final shot consumed"), Final->IsActorBeingDestroyed());
  int32 Columns = 0;
  int32 Novas = 0;
  for (TActorIterator<AActor> It(World); It; ++It)
  {
    TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
    for (auto* Mesh : Meshes)
    {
      Columns += Mesh->GetComponentLocation().Y > 3200. && Mesh->GetComponentScale().X > 12. &&
          !It->IsA<ABigBlast>();
      if (Mesh->GetMaterial(0) && Mesh->GetMaterial(0)->GetMaterial()->GetFName() == TEXT("M_SnapNova"))
      {
        ++Novas;
      }
    }
  }
  TestEqual(TEXT("The big blast replaces the crossed column"), Columns, 0);
  TestEqual(TEXT("The big blast replaces the nova"), Novas, 0);
  Dummy->Tick(.7f);
  TestFalse(TEXT("Finisher light fades after defeat"), Light && Light->IsVisible());
  auto* GroundActor = World->SpawnActor<AActor>();
  auto* GroundMesh = NewObject<UStaticMeshComponent>(GroundActor);
  GroundActor->SetRootComponent(GroundMesh);
  GroundMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
  GroundMesh->SetCollisionProfileName(TEXT("BlockAll"));
  GroundMesh->SetWorldLocation(FVector(0,5000,-50));
  GroundMesh->RegisterComponent();
  auto* Cloud = World->SpawnActor<ABlastCloud>(FVector(0,5000,120),FRotator::ZeroRotator);
  Cloud->Init(160.f,true);
  TestFalse(TEXT("Cloud does not intercept shots"), Cloud->GetRootComponent()->IsCollisionEnabled());
  int32 Marks = 0;
  for (TActorIterator<AActor> It(World); It; ++It)
  {
    auto* Mesh = It->FindComponentByClass<UStaticMeshComponent>();
    if (Mesh && Mesh->GetMaterial(0) && Mesh->GetMaterial(0)->GetMaterial()->GetFName() == TEXT("M_BlastScorch"))
    {
      ++Marks;
      TestTrue(TEXT("Scorch sits on floor"), FMath::Abs(Mesh->GetComponentLocation().Z-.6)<.05);
      TestFalse(TEXT("Scorch does not block hands"), Mesh->IsCollisionEnabled());
    }
  }
  TestEqual(TEXT("Finisher and test floor marks"), Marks, 2);
  auto* Pair = World->SpawnActor<ASnapFireball>(FVector(610,3100,135), FRotator(0,90,0));
  Pair->EnableSnapArc();
  Pair->Tick(.02f);
  TestTrue(TEXT("Single launches immediately at 27 m/s"), FMath::IsNearlyEqual(Pair->GetActorLocation().Y,3154.,.1));
  TestTrue(TEXT("Other hand joins in flight"), Pair->JoinSnap(FVector(680,3100,135)));
  TestFalse(TEXT("Cannot add a third hand"), Pair->JoinSnap(FVector(550,3100,135)));
  Pair->Tick(.036f);
  TestTrue(TEXT("Converges between hands"), Pair->GetActorLocation().X > 610 && Pair->GetActorLocation().X < 645);
  Pair->Tick(.036f);
  TestFalse(TEXT("No explosion at junction"), FarEnemy->IsDefeated());
  Pair->Tick(.15f);
  TestTrue(TEXT("Paired hit bypasses stacking"), FarEnemy->IsDefeated() && Pair->IsHidden());
  Pair->Tick(ABigBlast::WindUp + .02f);
  TestTrue(TEXT("Paired eruption launches Manny"),
      FarEnemy->FindComponentByClass<USkeletalMeshComponent>()->IsSimulatingPhysics(TEXT("pelvis")));
  const FTransform Launch(FRotator(0,90,0), FVector(5000,0,900));
  auto* Snap = World->SpawnActorDeferred<ASnapFireball>(ASnapFireball::StaticClass(), Launch);
  Snap->EnableSnapArc();
  Snap->FinishSpawning(Launch);
  if (!Snap->HasActorBegunPlay()) Snap->DispatchBeginPlay();
  ASnapBolt* Line = nullptr;
  for (TActorIterator<ASnapBolt> It(World); It; ++It)
  {
    if (It->GetActorLocation().X > 4000.) Line = *It;
  }
  if (TestNotNull(TEXT("Snap draws a bolt"), Line))
  {
    TInlineComponentArray<UStaticMeshComponent*> Parts(Line);
    TArray<FName> Looks;
    for (auto* Part : Parts)
    {
      if (Part->GetMaterial(0)) Looks.Add(Part->GetMaterial(0)->GetMaterial()->GetFName());
    }
    TestTrue(TEXT("Bolt is one line"), Looks.Num() == 1 && Looks.Contains(TEXT("M_SnapBolt")));
    Snap->Tick(.05f);
    // This bare world does not route Destroy() to EndPlay.
    Snap->EndPlay(EEndPlayReason::Destroyed);
    TestFalse(TEXT("Bolt outlives the shot"), Line->IsActorBeingDestroyed());
    TestTrue(TEXT("Bolt burns out soon after"), Line->GetLifeSpan() > 0.f && Line->GetLifeSpan() < .5f);
  }
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
