#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyBreak.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "SnapFireball.h"
#include "GloveFX.h"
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
#include "Materials/MaterialInstanceDynamic.h"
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
  const auto Count = [World](UClass* Class)
  {
    int32 Total = 0;
    for (TActorIterator<AActor> It(World, Class); It; ++It) ++Total;
    return Total;
  };
  using Pose = AIsdkSamplePawnClass::ECastPose;
  using Input = AIsdkSamplePawnClass::FCastHand;
  Player->InitCastRings();
  auto Color = [&](int32 Side)
  {
    auto* Mat = Cast<UMaterialInstanceDynamic>(Player->CastRings[Side]->GetMaterial(0));
    FLinearColor Value = FLinearColor::Black;
    TestTrue(TEXT("Circle accepts tint"),Mat && Mat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Color")),Value));
    return Value;
  };
  Player->LoadStarterInventory();
  TestEqual(TEXT("Sulfur pocket only"), Bag->GetSlots(EInventoryPocket::Pouch).Num(),1);
  TestNull(TEXT("No ring required"),Bag->GetActiveCircle());
  TestEqual(TEXT("Six sulfur"),Bag->CountOf(Player->Sulfur),6);
  Bag->TakeOne(EInventoryPocket::Pouch,0);
  Player->RefillSulfur(8.1f);
  TestEqual(TEXT("Sulfur restocks"),Bag->CountOf(Player->Sulfur),6);
  TestTrue(TEXT("Palm"),Player->ReadPose(FVector4(1.2,1.3,1.1,.9))==Pose::Create);
  TestTrue(TEXT("Two fingers"),Player->ReadPose(FVector4(1.1,1.2,.5,.45))==Pose::Attack);
  TestTrue(TEXT("Fist"),Player->ReadPose(FVector4(.6,.5,.6,.54))==Pose::Break);
  TestTrue(TEXT("Index alone"),Player->ReadPose(FVector4(1,.5,.5,.5))==Pose::Point);
  TestTrue(TEXT("Unknown pose is not a point"),Player->ReadPose(FVector4(.8,.8,.8,.8))==Pose::None);
  TestTrue(TEXT("Unlock and cancel cues loaded"),Player->CircleEquipSound && Player->CircleFizzleSound);
  const auto Hand=[](FVector P,Pose Type){ return Input{true,P,P,P,P,Type}; };
  const auto Step=[&](Input Left,Input Right,float Dt=.06f)
  {
    Input Pair[] = {Left,Right};
    Player->ProcessCasting(Pair,Dt);
  };
  const Input Together=Hand(FVector(30,0,120),Pose::Create);
  const Input Idle=Hand(FVector(20,60,110),Pose::None);
  const Input Open=Hand(FVector(90,0,1),Pose::Create);
  const auto Clap=[&](){ Step(Together,Together); Step(Idle,Hand(FVector(40,-20,90),Pose::None)); };
  Step(Idle,Open);
  TestEqual(TEXT("Touch without clap"),Count(AAlchemyWall::StaticClass()),0);
  Clap();
  Step(Hand(FVector(40,30,100),Pose::Break),Hand(FVector(40,-30,100),Pose::Attack));
  TestTrue(TEXT("Red fist, violet two fingers"),Color(0).R>.95 && Color(0).B<.1 && Color(1).B>.95 && Color(1).R>.5);
  Step(Idle,Open);
  TestTrue(TEXT("Open palm blue"),Color(1).B>.95 && Color(1).R<.1);
  TestEqual(TEXT("Wait for second palm"),Count(AAlchemyWall::StaticClass()),0);
  Step(Idle,Open,.1f);
  TestEqual(TEXT("One palm creates one wall"),Count(AAlchemyWall::StaticClass()),1);
  for (TActorIterator<AAlchemyWall> It(World); It; ++It)
  {
    auto* Wall=*It;
    TestTrue(TEXT("Regular wall"),Wall->GetActorScale3D().Equals(FVector::OneVector));
    Wall->Tick(.4f);
    FHitResult Face;
    if (TestTrue(TEXT("Reach front face"),World->LineTraceSingleByChannel(Face,FVector(0,0,110),
        FVector(300,0,110),ECC_Visibility,FCollisionQueryParams(NAME_None,false,Player))))
    {
      const Input Fist=Hand(Face.ImpactPoint,Pose::Break);
      Step(Fist,Idle);
      TestFalse(TEXT("No repeat on old clap"),Wall->IsActorBeingDestroyed());
      Clap();
      Step(Fist,Idle);
      TestTrue(TEXT("Left fist shatters wall"),Wall->IsActorBeingDestroyed());
    }
    break;
  }
  Clap();
  Step(Open,Idle);
  Step(Open,Hand(FVector(90,40,1),Pose::Create));
  TestEqual(TEXT("One wide wall"),Count(AAlchemyWall::StaticClass()),1);
  TestTrue(TEXT("Gold on both hands"),Color(0).R>.95 && Color(0).G>.5 && Color(0).Equals(Color(1)));
  for (TActorIterator<AAlchemyWall> It(World); It; ++It)
  {
    TestTrue(TEXT("Double width"),It->GetActorScale3D().X==2.);
    It->Destroy();
  }
  Clap();
  Step(Idle,Hand(Open.Palm,Pose::Break));
  TestEqual(TEXT("Scenery cracks"),Count(AAlchemyBreak::StaticClass()),2);
  TestTrue(TEXT("Floor survives"),Floor->IsQueryCollisionEnabled());
  const Input Select=Hand(FVector(45,-25,115),Pose::Attack);
  const Input WallPalm=Hand(FVector(45,-63,115),Pose::Create);
  Input DownL=Hand(FVector(45,-25,100),Pose::Create);
  Input DownR=Hand(FVector(45,25,100),Pose::Create);
  DownL.PalmNormal=DownR.PalmNormal=-FVector::UpVector;
  const Input Point=Hand(DownR.Palm,Pose::Point);
  Clap();
  Step(Select,Idle,.21f);
  Step(Select,Point,.11f);
  Step(Select,{},.05f);
  Step(Select,Point,.1f);
  TestTrue(TEXT("Tracking gap interrupts unlock"),Player->LockedPower==Pose::Attack);
  Step(Select,Point,.06f);
  TestTrue(TEXT("Unlock stays armed with white rings"),Player->bWallReady && Player->LockedPower==Pose::None &&
      Color(0).Equals(FLinearColor::White) && Color(1).Equals(Color(0)));
  Step(Select,Idle,.25f);
  TestTrue(TEXT("Old selection cannot relock itself"),Player->LockedPower==Pose::None);
  Step(Select,Hand(DownR.Palm,Pose::Break),.21f);
  TestTrue(TEXT("Reselect red without clap"),Player->LockedPower==Pose::Break);
  Step(Hand(DownL.Palm,Pose::Point),Open,.16f);
  const double StartSize=Player->CastRings[0]->GetComponentScale().X;
  Step(Hand(DownL.Palm,Pose::Point),Open,.2f);
  TestTrue(TEXT("Shrinking during cancel"),Player->CastRings[0]->GetComponentScale().X<StartSize);
  Step(Hand(DownL.Palm,Pose::Point),Open,.1f);
  TestTrue(TEXT("Cancel clears rings and releases movement"),!Player->bWallReady &&
      !Player->CastRings[0]->IsVisible() && !Player->CastRings[1]->IsVisible());
  TestTrue(TEXT("Cancel sparks"),Player->Gloves->CountPuffs()>0);
  TestEqual(TEXT("No red cast during point"),Count(AAlchemyBreak::StaticClass()),2);
  Clap();
  Step(Open,Idle);
  Step(Open,Point,.16f);
  Step(Open,Idle,.4f);
  TestTrue(TEXT("Unlock clears buffered floor touch"),Player->FirstPalm==INDEX_NONE && Player->bWallReady);
  Step(Idle,Point,.46f);
  TestFalse(TEXT("Right cancels without a lock"),Player->bWallReady);
  TestEqual(TEXT("No accidental cover"),Count(AAlchemyWall::StaticClass()),0);
  Clap();
  Step(DownL,DownR,.26f);
  Step(Idle,Point,.46f);
  TestFalse(TEXT("Cancel gold"),Player->bWallReady);
  Clap();
  Step(DownL,DownR,.26f);
  TestTrue(TEXT("Two palms lock gold"),Player->LockedPower==Pose::GreatWall && Color(0).Equals(Color(1)));
  Step({},Open);
  TestEqual(TEXT("Single palm releases gold"),Count(AAlchemyWall::StaticClass()),1);
  for (TActorIterator<AAlchemyWall> It(World); It; ++It)
  {
    TestTrue(TEXT("Locked double width"),It->GetActorScale3D().X==2.);
    It->Destroy();
  }
  Clap();
  Step(Idle,DownR,.36f);
  TestTrue(TEXT("Right locks blue"),Player->LockedPower==Pose::Create);
  Step(Hand(Open.Palm,Pose::Break),Idle);
  TestEqual(TEXT("Left fist casts blue"),Count(AAlchemyWall::StaticClass()),1);
  for (TActorIterator<AAlchemyWall> It(World); It; ++It) It->Destroy();
  Clap();
  Step(Hand(DownL.Palm,Pose::Break),Idle,.21f);
  TestTrue(TEXT("Left locks red"),Player->LockedPower==Pose::Break);
  Step({},Open);
  TestEqual(TEXT("Right palm breaks scenery"),Count(AAlchemyBreak::StaticClass()),3);
  auto* Side=World->SpawnActor<AActor>();
  auto* Surface=NewObject<UStaticMeshComponent>(Side);
  Side->SetRootComponent(Surface);
  Surface->SetStaticMesh(Floor->GetStaticMesh());
  Surface->SetCollisionProfileName(TEXT("BlockAll"));
  Surface->SetWorldTransform(FTransform(FQuat::Identity,FVector(500,-115,120),FVector(16,1,3)));
  Surface->RegisterComponent();
  auto* WallTarget=World->SpawnActor<AFireSentry>(FVector(600,150,135),FRotator::ZeroRotator);
  Clap();
  Step(Select,Idle,.12f);
  TestTrue(TEXT("Preview alone is not a lock"),Player->LockedPower==Pose::None);
  Step(Select,Idle,.09f);
  TestTrue(TEXT("Left selects violet for both"),Player->LockedPower==Pose::Attack && Player->SelectorHand==0 && Color(0).Equals(Color(1)));
  Step({},Idle,.12f);
  Step(Idle,DownR,.4f);
  TestTrue(TEXT("Palm does not replace violet"),Player->LockedPower==Pose::Attack);
  Clap();
  Clap();
  TestTrue(TEXT("Repeated claps refresh the lock"),Player->bWallReady && Player->LockedPower==Pose::Attack);
  Step(Hand(Select.Palm,Pose::Break),Idle);
  TestTrue(TEXT("Fist stays violet"),Color(0).B>.95 && Color(0).R>.5);
  const int32 Breaks=Count(AAlchemyBreak::StaticClass());
  Step(Select,WallPalm,.014f);
  TestTrue(TEXT("Right palm casts left-selected attack immediately"),Count(AWallSpike::StaticClass())>0);
  TestEqual(TEXT("No cover instead of attack"),Count(AAlchemyWall::StaticClass()),0);
  TestEqual(TEXT("No dismantling"),Count(AAlchemyBreak::StaticClass()),Breaks);
  TestTrue(TEXT("Cast spent once"),!Player->bWallReady && Player->LockedPower==Pose::None);
  for (TActorIterator<AWallSpike> It(World); It; ++It) It->Tick(1.f);
  TestTrue(TEXT("Wall wave reaches target"),WallTarget->IsDefeated());
  for (TActorIterator<AWallSpike> It(World); It; ++It) It->Destroy();
  WallTarget->Destroy();
  // One clap from side cover through the aerial finisher.
  FActorSpawnParameters Owned;
  Owned.Owner = Player;
  auto* Shooter = World->SpawnActor<AFireSentry>(FVector(600,0,135),FRotator::ZeroRotator,Owned);
  auto* Runner = World->SpawnActor<AFireSentry>(FVector(460,120,135),FRotator::ZeroRotator,Owned);
  Player->Sentries = {Shooter,Runner};
  Clap();
  Step(Idle,WallPalm);
  TestEqual(TEXT("Side cover"),Count(AAlchemyWall::StaticClass()),1);
  for (TActorIterator<AAlchemyWall> It(World); It; ++It)
  {
    It->Tick(.4f);
    const Input Punch = Hand(FVector(35,0,130),Pose::Break);
    Step(Idle,Punch);
    TestFalse(TEXT("Uncharged fist leaves cover intact"),It->IsActorBeingDestroyed());
    Owned.Owner = Shooter;
    auto* Ball = World->SpawnActor<ASnapFireball>(Shooter->GetActorLocation(),FRotator(0,180,0),Owned);
    Ball->SetHostile();
    for (int32 I=0; I<100 && IsValid(Ball); ++I) Ball->Tick(.02f);
    TestTrue(TEXT("Blocked fire charges cover"),It->CanCounter(Player));
    Step(Idle,Punch);
    break;
  }
  TestEqual(TEXT("Fist counters without clap"),Count(AAlchemyWall::StaticClass()),0);
  for (TActorIterator<AAlchemyBreak> It(World); It; ++It) It->Tick(.42f);
  TestTrue(TEXT("Returned stones drop shooter and trigger rush"),Shooter->IsDefeated() && Runner->IsRushing());
  const FVector AimAtPlayer(0,0,130);
  for (int32 I=0; I<30; ++I)
    Runner->AdvanceRush(AimAtPlayer-Runner->GetActorLocation(),.02f);
  TestTrue(TEXT("Runner closes distance on the floor"),Runner->GetActorLocation().X<370.);
  Runner->SetActorLocation(FVector(350,0,135)); // Within capsule radius of the wall probe.
  Step(Select,Idle,.21f);
  TestTrue(TEXT("Free attack lock after counter"),Player->LockedPower==Pose::Attack);
  Step(Hand(WallPalm.Palm,Pose::Break),Idle);
  for (int32 I=0; I<35; ++I)
    for (TActorIterator<AWallSpike> It(World); It; ++It) It->Tick(.02f);
  TestTrue(TEXT("Runner stays targetable"),Runner->IsAirborne() && !Runner->IsDefeated());
  Runner->Tick(.65f);
  TestTrue(TEXT("Runner lifted"),Runner->GetActorLocation().Z>185.);
  View->SetWorldRotation(FRotator(5,10,0)); // Deliberately off target to exercise gaze assist.
  TestTrue(TEXT("Snap during lift"),Player->TrySnap(FVector(30,20,150),false));
  for (TActorIterator<ASnapFireball> It(World); It; ++It)
    for (int32 I=0; I<40 && IsValid(*It) && !Runner->IsDefeated(); ++I) It->Tick(.02f);
  TestTrue(TEXT("Single aerial snap finishes"),Runner->IsDefeated());
  View->SetWorldRotation(FRotator::ZeroRotator);
  for (TActorIterator<AWallSpike> It(World); It; ++It) It->Destroy();
  Player->Sentries.Reset();
  Shooter->Destroy();
  Runner->Destroy();
  Side->Destroy();
  Clap();
  Step(Idle,Select,.21f);
  TestTrue(TEXT("Right hand locks"),Player->LockedPower==Pose::Attack && Player->SelectorHand==1);
  Step({}, {},4.1f);
  TestTrue(TEXT("Timeout releases attack lock"),Player->LockedPower==Pose::None);
  auto* Enemy=World->SpawnActor<AFireSentry>(FVector(600,0,135),FRotator::ZeroRotator);
  Clap();
  Step(Idle,Hand(Open.Palm,Pose::Attack));
  TestTrue(TEXT("Two finger cast"),Count(AWallSpike::StaticClass())>0);
  for (TActorIterator<AWallSpike> It(World); It; ++It) It->Tick(1.f);
  TestTrue(TEXT("Pillars hit"),Enemy->IsDefeated());
  TestEqual(TEXT("Pillars never make cover wall"),Count(AAlchemyWall::StaticClass()),0);
  Clap();
  Step({}, {},4.1f);
  TestFalse(TEXT("Timeout unlocks locomotion"),Player->bWallReady);
  Player->bPouchOpen=true;
  Clap();
  TestFalse(TEXT("Pouch prevents clap"),Player->bWallReady);
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
