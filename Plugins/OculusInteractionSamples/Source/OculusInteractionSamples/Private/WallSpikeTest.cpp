#if WITH_DEV_AUTOMATION_TESTS
#include "WallSpike.h"
#include "PillarBurst.h"
#include "AlchemyWall.h"
#include "SnapFireball.h"
#include "FireSentry.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWallSpikeTest, "Alchemy.Wall.Spike",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWallSpikeTest::RunTest(const FString&)
{
  UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  auto* Caster = World->SpawnActor<AActor>();
  auto CountBursts = [&]()
  {
    int32 Total = 0;
    for (TActorIterator<APillarBurst> It(World); It; ++It)
    {
      TestTrue(TEXT("Spatial stone sound loaded"),It->HasAudio());
      TestEqual(TEXT("Dust on both sides of each pillar"),It->CountDust(),6);
      TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
      int32 Rocks = 0;
      for (auto* Part : Parts)
      {
        TestFalse(TEXT("Rise effects never block traces"),Part->IsQueryCollisionEnabled());
        if (Part->IsSimulatingPhysics()) ++Rocks;
      }
      TestEqual(TEXT("Four loose chips per pillar"),Rocks,12);
      ++Total;
    }
    return Total;
  };
  auto AddWall = [&](UStaticMesh* Mesh, FTransform Pose)
  {
    auto* Actor = World->SpawnActor<AActor>();
    auto* Wall = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Wall);
    Wall->SetStaticMesh(Mesh);
    Wall->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetWorldTransform(Pose);
    Wall->RegisterComponent();
    return Wall;
  };
  auto* Mock = AddWall(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
      FTransform(FQuat::Identity,FVector(800,-450,120),FVector(16,1,3)));
  auto CheckWave = [&](bool bFloor)
  {
    const int32 BeforeFX = CountBursts();
    FHitResult Hit;
    const FVector Eye(400,bFloor ? 0 : -340,150);
    if (!TestTrue(TEXT("Touch surface"), World->LineTraceSingleByChannel(Hit,
        bFloor ? FVector(400,0,60) : FVector(400,-310,120),
        bFloor ? FVector(400,0,-60) : FVector(400,-600,120),ECC_Visibility))) return;
    TestNull(TEXT("No target keeps normal placement"),AWallSpike::CastFrom(*Caster,Hit,Eye,FVector::ForwardVector));
    auto* Enemy = World->SpawnActor<AFireSentry>(FVector(1000,0,135),FRotator::ZeroRotator);
    auto* Wave = AWallSpike::CastFrom(*Caster,Hit,Eye,FVector::ForwardVector);
    if (TestNotNull(TEXT("Connected wall launches pulse"),Wave))
    {
      TArray<AWallSpike*> Row;
      for (TActorIterator<AWallSpike> It(World); It; ++It)
        if (*It != Wave) Row.Add(*It);
      Row.Sort([](const AWallSpike& A,const AWallSpike& B){ return A.GetActorLocation().X < B.GetActorLocation().X; });
      TestEqual(TEXT("Six metres gives three sites on either surface"),Row.Num(),2);
      const FVector Start(400,bFloor ? 0 : -300,bFloor ? 85 : 120);
      for (auto* Site : Row) Site->Tick(.4f);
      if (Row.Num()==2)
      {
        FHitResult Early;
        TestTrue(TEXT("First site solid before second"),World->LineTraceSingleByChannel(Early,
            Start,Start+FVector(500,0,0),ECC_Visibility) && Early.GetActor()==Row[0]);
        TestFalse(TEXT("Second site still rising"),World->LineTraceTestByChannel(
            Start+FVector(300,0,0),Start+FVector(500,0,0),ECC_Visibility));
      }
      Wave->Tick(.4f);
      TestFalse(TEXT("No damage while travelling"),Enemy->IsDefeated());
      for (auto* Site : Row) Site->Tick(.6f);
      Wave->Tick(.4f);
      TestTrue(TEXT("Stone strikes enemy"),Enemy->IsDefeated());
      auto* Body = Enemy->FindComponentByClass<USkeletalMeshComponent>();
      if (bFloor)
        TestTrue(TEXT("Launch skyward"),Body && Body->IsSimulatingPhysics(TEXT("pelvis")) &&
            Body->GetPhysicsLinearVelocity(TEXT("pelvis")).Z > 900.);
      else
        TestTrue(TEXT("Launch away from wall"),Body && Body->GetPhysicsLinearVelocity(TEXT("pelvis")).Y > 0.);
      Wave->Tick(2.f);
      TestEqual(TEXT("One burst actor per site"),CountBursts()-BeforeFX,3);
      TestTrue(TEXT("Persistent stones stop ticking"),Wave->GetLifeSpan()==0.f && !Wave->IsActorTickEnabled());
      TInlineComponentArray<UStaticMeshComponent*> Stones(Wave);
      TestEqual(TEXT("Only three stones remain"),Stones.Num(),3);
      auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
      TArray<double> Centers;
      for (auto* Stone : Stones)
      {
        TestTrue(TEXT("Flat rectangular pillar"),Stone->GetStaticMesh()==Cube);
        Centers.Add(Stone->GetComponentLocation().X);
        TestTrue(TEXT("Pillar normal follows surface"),Stone->GetUpVector().Dot(Hit.ImpactNormal)>.99);
        TestTrue(TEXT("All stones solid"),Stone->IsVisible() &&
            Stone->GetComponentScale().Z > .6 && Stone->IsQueryCollisionEnabled());
      }
      Centers.Sort();
      TestTrue(TEXT("Three distinct steps along the wave"),Centers.Num()==3 &&
          Centers[1]-Centers[0]>60. && Centers[2]-Centers[1]>60.);
      Row.Add(Wave);
      const FVector End = Start + FVector(700,0,0);
      FHitResult Block;
      TestTrue(TEXT("Spike stops fist walk"),AAlchemyWall::SweepWalk(*World,Start,End,80,
          FCollisionQueryParams(),Block) && Block.GetActor()==Row[0] && !Block.bStartPenetrating);
      auto CountRocks = [&]()
      {
        int32 Count = 0;
        for (TActorIterator<AActor> It(World); It; ++It)
        {
          TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
          for (auto* Part : Parts) if (Part->IsSimulatingPhysics()) ++Count;
        }
        return Count;
      };
      const int32 Before = CountRocks();
      auto* Nearby = World->SpawnActor<AFireSentry>(Start+FVector(180,125,50),FRotator::ZeroRotator);
      auto* Hostile = World->SpawnActor<ASnapFireball>(Start,FRotator::ZeroRotator);
      Hostile->SetHostile();
      Hostile->Tick(.6f);
      TestTrue(TEXT("Cover stops hostile fire"),Hostile->IsActorBeingDestroyed() && !Row[0]->IsActorBeingDestroyed());
      TestFalse(TEXT("Hostile shot does not blast nearby targets"),Nearby->IsDefeated());
      auto* Shot = World->SpawnActor<ASnapFireball>(Start,FRotator::ZeroRotator);
      Shot->EnableSnapArc(bFloor);
      Shot->Tick(.15f);
      TestTrue(TEXT("Snap removes first cluster"),Row[0]->IsActorBeingDestroyed());
      auto* Launched = Nearby->FindComponentByClass<USkeletalMeshComponent>();
      TestTrue(TEXT("Blast launches nearby sentry away"),Nearby->IsDefeated() && Launched &&
          Launched->GetPhysicsLinearVelocity(TEXT("pelvis")).Y > 0.);
      Nearby->Destroy();
      TestEqual(TEXT("Single debris burst"),CountRocks()-Before,20);
      for (int32 I=1; I<Row.Num(); ++I)
      {
        Row[I]->Tick(.08f);
        TestFalse(TEXT("Chain has a delay"),Row[I]->IsActorBeingDestroyed());
        Row[I]->Tick(.09f);
        TestTrue(TEXT("Snap propagates to next site"),Row[I]->IsActorBeingDestroyed());
      }
      TestEqual(TEXT("All sites shatter once"),CountRocks()-Before,20*Row.Num());
      TestFalse(TEXT("Path opens immediately"),AAlchemyWall::SweepWalk(*World,Start,End,80,
          FCollisionQueryParams(),Block));
      if (IsValid(Shot)) Shot->Destroy();
    }
    Enemy->Destroy();
  };
  CheckWave(false);
  Mock->GetOwner()->Destroy();
  auto* Floor = AddWall(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
      FTransform(FQuat::Identity,FVector(800,0,-50),FVector(16,6,1)));
  CheckWave(true);
  auto Raise = [&](double X) -> AWallSpike*
  {
    FHitResult Touch;
    const FVector Start(X,-200,70);
    if (!World->LineTraceSingleByChannel(Touch,Start,Start-FVector(0,0,120),ECC_Visibility)) return nullptr;
    auto* Target = World->SpawnActor<AFireSentry>(FVector(X,0,135),FRotator::ZeroRotator);
    auto* Stone = AWallSpike::CastFrom(*Caster,Touch,Start,FVector::RightVector);
    if (Stone) Stone->Tick(1.f);
    Target->Destroy();
    return Stone;
  };
  auto* First = Raise(200);
  auto* Second = Raise(500);
  auto* Third = Raise(800);
  auto* Behind = Raise(1100);
  auto* FarStone = Raise(1560);
  auto* Barrier = AddWall(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
      FTransform(FQuat::Identity,FVector(950,0,130),FVector(.1,5,3)));
  if (TestTrue(TEXT("Five solid clusters"),First && Second && Third && Behind && FarStone))
  {
    auto* Snap = World->SpawnActor<ASnapFireball>(FVector(200,-180,100),FRotator(0,90,0));
    Snap->EnableSnapArc();
    Snap->Tick(.1f);
    TestTrue(TEXT("Snap starts chain"),First->IsActorBeingDestroyed());
    Second->Tick(.08f);
    Third->Tick(.2f);
    TestFalse(TEXT("Second waits"),Second->IsActorBeingDestroyed());
    TestFalse(TEXT("Third outside first radius"),Third->IsActorBeingDestroyed());
    Second->Tick(.09f);
    TestTrue(TEXT("Second explodes"),Second->IsActorBeingDestroyed());
    Third->Tick(.17f);
    TestTrue(TEXT("Third explodes after second"),Third->IsActorBeingDestroyed());
    Behind->Tick(.2f);
    TestFalse(TEXT("Cover stops chain"),Behind->IsActorBeingDestroyed());
    FHitResult Break;
    Break.ImpactPoint = FVector(1100,0,100);
    Break.ImpactNormal = FVector::UpVector;
    Behind->Shatter(Break,true);
    FarStone->Tick(.2f);
    TestFalse(TEXT("No distant chain"),FarStone->IsActorBeingDestroyed());
    FarStone->Destroy();
  }
  Barrier->GetOwner()->Destroy();
  Floor->GetOwner()->Destroy();
  const FVector Origin(0,2000,95);
  auto* Far = World->SpawnActor<AFireSentry>(Origin+FVector(400,0,40),FRotator::ZeroRotator);
  auto* Shielded = World->SpawnActor<AFireSentry>(Origin+FVector(0,180,40),FRotator::ZeroRotator);
  auto* Shield = AddWall(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
      FTransform(FQuat::Identity,Origin+FVector(0,90,0),FVector(2,.1,2)));
  auto SendRock = [&](FVector Offset)
  {
    auto* Chips = AAlchemyWall::CreateDebris(*World,Origin);
    FHitResult Impact;
    Impact.ImpactPoint = Origin;
    Impact.ImpactNormal = Offset.GetSafeNormal();
    AAlchemyWall::ThrowFragment(*Chips,Impact,FQuat::Identity,Origin,FVector(.15),false);
    auto* Rock = Chips->FindComponentByClass<UStaticMeshComponent>();
    auto* Blast = NewObject<USpikeBlast>(Chips);
    Blast->RegisterComponent();
    Blast->Start(Origin);
    for (FVector Location : {Origin+Offset,Origin})
    {
      Rock->SetWorldLocation(Location,false,nullptr,ETeleportType::TeleportPhysics);
      Rock->SetPhysicsLinearVelocity(Offset.GetSafeNormal()*600.);
      Blast->TickComponent(.016f,LEVELTICK_All,nullptr);
    }
    Chips->Destroy();
  };
  SendRock(FVector(0,220,0));
  TestTrue(TEXT("Cover blocks pressure and fragments"),!Shielded->IsDefeated() && Shielded->GetStacks()==0);
  TestTrue(TEXT("Distant miss does no damage"),!Far->IsDefeated() && Far->GetStacks()==0);
  SendRock(FVector(450,0,0));
  TestEqual(TEXT("One fragment cannot score twice"),Far->GetStacks(),1);
  for (int32 I=0; I<AFireSentry::MaxStacks; ++I) SendRock(FVector(450,0,0));
  TestTrue(TEXT("Accumulated shard damage defeats sentry"),Far->IsDefeated());
  Far->Destroy();
  Shielded->Destroy();
  Shield->GetOwner()->Destroy();
  for (const auto& Context : GEngine->GetWorldContexts())
  {
    if (Context.WorldType != EWorldType::Editor || !Context.World() ||
        !Context.World()->GetName().Contains(TEXT("FMATunnel"))) continue;
    AddInfo(TEXT("Testing FMATunnel collision geometry"));
    for (TActorIterator<AStaticMeshActor> It(Context.World()); It; ++It)
    {
      auto* Part = It->GetStaticMeshComponent();
      if (Part->GetStaticMesh() && Part->IsQueryCollisionEnabled() &&
          Part->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block &&
          Part->Bounds.GetBox().Intersect(FBox(FVector(300,-650,-60),FVector(1100,100,250))))
        AddWall(Part->GetStaticMesh(),Part->GetComponentTransform());
    }
    CheckWave(false);
    CheckWave(true);
    break;
  }
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
