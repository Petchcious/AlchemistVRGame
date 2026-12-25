#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyBreak.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "FinisherWave.h"
#include "SnapFireball.h"
#include "GloveFX.h"
#include "InventoryComponent.h"
#include "InventoryItemDefinition.h"
#include "IsdkSamplePawnClass.h"
#include "WallSpike.h"
#include "StonePrison.h"
#include "StoneTechnique.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "AssetCompilingManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombinationTest, "Alchemy.Casting.Combinations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCombinationTest::RunTest(const FString&)
{
  using P=EAlchemyPose;
  TSet<EAlchemyRecipe> Unique;
  const P Poses[]={P::None,P::Create,P::Attack,P::Break,P::Point,P::Prison};
  for (P Left : Poses)
    for (P Right : Poses)
    {
      const auto* Recipe=FAlchemyRecipe::Resolve(Left,Right);
      TestTrue(TEXT("Order independent"),Recipe==FAlchemyRecipe::Resolve(Right,Left));
      if (Recipe) Unique.Add(Recipe->Spell);
      if (Left==P::None || Left==P::Point) TestNull(TEXT("Incomplete and cancel poses never cast"),Recipe);
    }
  TestEqual(TEXT("Ten distinct formulas"),Unique.Num(),10);
  const auto* Wave=FAlchemyRecipe::Resolve(P::Attack,P::Create);
  const auto* Counter=FAlchemyRecipe::Resolve(P::Break,P::Create);
  for (float Hz : {36.f,72.f,90.f,120.f})
  {
    FAlchemyCombination State;
    auto Sample=[&](const FAlchemyRecipe* Pair,bool Both,bool Moving,float Seconds)
    {
      for (int32 I=0; I<FMath::RoundToInt(Hz*Seconds); ++I)
        State.Update(Pair,Both,Moving,1.f/Hz);
    };
    Sample(Wave,true,false,.1f);
    TestNull(TEXT("First pair needs a short hold"),State.Preview);
    Sample(Wave,true,false,.1f);
    TestTrue(TEXT("First pair picked"),State.Preview==Wave);
    Sample(Counter,true,true,.35f);
    TestTrue(TEXT("Keep wave while reaching"),State.Preview==Wave);
    Sample(Counter,true,false,.45f);
    TestTrue(TEXT("No sticky wave after reach"),State.Preview==Counter);
    Sample(nullptr,false,false,.2f);
    TestTrue(TEXT("Brief occlusion allowed"),State.Preview==Counter);
    Sample(nullptr,false,false,.1f);
    TestNull(TEXT("Expired tracking grace"),State.Preview);
    Sample(Wave,true,false,.2f);
    Sample(Counter,true,false,.2f);
    Sample(Wave,true,false,.1f);
    Sample(Counter,true,false,.2f);
    TestTrue(TEXT("Passing pairs never replace the rings"),State.Preview==Wave);
    Sample(nullptr,true,false,.2f);
    TestTrue(TEXT("Rings stay through a sign that fits nothing"),State.Preview==Wave);
    Sample(Counter,true,false,.35f);
    TestTrue(TEXT("Held change replaces the rings"),State.Preview==Counter);
    Sample(nullptr,true,false,.5f);
    TestNull(TEXT("Lasting mismatch clears"),State.Preview);
    Sample(FAlchemyRecipe::Resolve(P::Create,P::Create),true,false,.35f);
    TestNull(TEXT("Open palms after a clap are not a choice yet"),State.Preview);

    // Opening a fist one finger at a time passes point, two and three fingers.
    FSteadySign Sign;
    const auto See=[&](P Pose,float Seconds)
    {
      int32 Changes=0;
      for (int32 I=0; I<FMath::RoundToInt(Hz*Seconds); ++I)
      {
        const P Before=Sign.Pose;
        Sign.Update(Pose,true,1.f/Hz);
        Changes+=Before!=Sign.Pose;
      }
      return Changes;
    };
    See(P::Break,.2f);
    int32 Changes=See(P::Point,.08f)+See(P::Attack,.08f)+See(P::None,.06f)+See(P::Prison,.08f)+See(P::Create,.25f);
    TestTrue(TEXT("Fist to palm changes the ring once"),Changes==1 && Sign.Pose==P::Create);
    Changes=0;
    for (int32 I=0; I<Hz; ++I) { Sign.Update(I%2 ? P::Prison : P::Create,true,1.f/Hz); Changes+=Sign.Pose!=P::Create; }
    TestEqual(TEXT("Jitter between two signs shows one ring"),Changes,0);
  }
  return true;
}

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
  const auto Glow=[&](int32 Ring)
  {
    auto* Mat=Cast<UMaterialInstanceDynamic>(Player->CastRings[Ring]->GetMaterial(0));
    float Value=0.f;
    TestTrue(TEXT("Circle accepts glow"),Mat && Mat->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Glow")),Value));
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
  const FVector4 Loose(1.,1.,.95,.69); // Little finger between three fingers and palm.
  TestTrue(TEXT("Finger on the limit keeps the held sign"),Player->ReadPose(Loose,Pose::Create)==Pose::Create &&
      Player->ReadPose(Loose,Pose::Prison)==Pose::Prison);
  TestTrue(TEXT("Clear sign beats the held one"),Player->ReadPose(FVector4(.6,.5,.6,.54),Pose::Create)==Pose::Break &&
      Player->ReadPose(FVector4(1.2,1.3,1.1,.9),Pose::Break)==Pose::Create);
  TestTrue(TEXT("Reach cue loaded"),Player->ReachSealSound!=nullptr);
  TestTrue(TEXT("Unlock and cancel cues loaded"),Player->CircleEquipSound && Player->CircleFizzleSound);
  const auto Hand=[](FVector P,Pose Type){ return Input{true,P,P,P,P,Type}; };
  const auto Step=[&](Input Left,Input Right,float Dt=.06f)
  {
    Input Pair[] = {Left,Right};
    Player->ProcessCasting(Pair,Dt);
  };
  const auto Settle=[&](Input Left,Input Right,float Seconds=.6f)
  {
    for (int32 I=0; I<FMath::RoundToInt(Seconds*50.f); ++I) Step(Left,Right,.02f);
  };
  const Input Together=Hand(FVector(30,0,120),Pose::Create);
  const Input Idle=Hand(FVector(20,60,110),Pose::None);
  const Input Open=Hand(FVector(90,0,1),Pose::Create);
  const auto Clap=[&](){ Step(Together,Together); Step(Idle,Hand(FVector(40,-20,90),Pose::None)); };
  Step(Idle,Open);
  TestEqual(TEXT("Touch without clap"),Count(AAlchemyWall::StaticClass()),0);
  using R=EAlchemyRecipe;
  const auto Ready=[&](R Spell)
  {
    return Player->Combination.Preview && Player->Combination.Preview->Spell==Spell;
  };
  const Input Select=Hand(FVector(45,-25,115),Pose::Attack);
  const Input WallPalm=Hand(FVector(45,-63,115),Pose::Create);
  const Input DownL=Hand(FVector(45,-25,100),Pose::Create);
  const Input DownR=Hand(FVector(45,25,100),Pose::Create);
  const Input FistL=Hand(DownL.Palm,Pose::Break), FistR=Hand(DownR.Palm,Pose::Break);
  const Input Point=Hand(DownR.Palm,Pose::Point);
  Clap();
  Step(Idle,Open,.5f);
  TestTrue(TEXT("One hand alone cannot cast"),Player->bWallReady && !Player->Combination.Preview);
  Settle(FistR,Select,.4f);
  TestTrue(TEXT("Fist and V select spear"),Ready(R::StoneSpear) && Player->CastLinks[0]->IsVisible());
  Settle(Select,DownR,.1f);
  TestFalse(TEXT("Short transition ignored"),Ready(R::StoneWave));
  Settle(Select,DownR,.5f);
  TestTrue(TEXT("Stable pair shows energy and outer rings"),Ready(R::StoneWave) &&
      Player->CastLinks[0]->IsVisible() && Player->CastLinks[1]->IsVisible() &&
      Player->CastRings[2]->IsVisible() && Color(2).Equals(Color(3)) && Color(2).B>.95);
  TestTrue(TEXT("Wave label matches recipe"),Player->RecipeLabel->IsVisible() &&
      Player->RecipeLabel->Text.ToString()==TEXT("STONE WAVE"));
  Settle(DownL,FistR,.3f);
  TestTrue(TEXT("Hand shows its new sign before the recipe changes"),Color(1).R>.95 && Ready(R::StoneWave));
  Settle(DownL,FistR,.3f);
  TestTrue(TEXT("New pair replaces wave without clap"),Ready(R::CounterWall));
  Settle(FistL,DownR);
  TestTrue(TEXT("Mirrored counter"),Ready(R::CounterWall));
  Step({},DownR,.26f);
  TestTrue(TEXT("Lost hand clears pair and links"),!Player->Combination.Preview && !Player->CastLinks[0]->IsVisible());
  Settle(DownL,DownR);
  Step(DownL,Point,.1f);
  TestTrue(TEXT("Passing point keeps the recipe"),Ready(R::GreatWall) && Player->CastLinks[0]->IsVisible());
  Step(DownL,DownR,.02f);
  Step(DownL,Point,.14f);
  const double StartSize=Player->CastRings[0]->GetComponentScale().X;
  Step(DownL,Point,.14f);
  TestTrue(TEXT("Cancel shrinks white ring"),Color(0).Equals(FLinearColor::White) &&
      Player->CastRings[0]->GetComponentScale().X<StartSize);
  Step(DownL,Point,.08f);
  TestTrue(TEXT("Cancel clears effects and releases walking"),!Player->bWallReady && !Player->CastRings[0]->IsVisible()
      && !Player->CastLinks[0]->IsVisible() && Player->Gloves->CountPuffs()>0);
  Clap();
  Settle(DownL,DownR,.3f);
  TestNull(TEXT("Clap alone does not flash the great wall"),Player->Combination.Preview);
  Settle(DownL,DownR);
  Step(DownL,Hand(FVector(90,0,18),Pose::Create),.04f);
  TestTrue(TEXT("Preview on floor before contact"),Ready(R::GreatWall) && Player->TouchPreview->IsVisible());
  Step(DownL,Hand(Open.Palm,Pose::Break),.04f);
  TestEqual(TEXT("Reach closes to a fist but keeps wide wall"),Count(AAlchemyWall::StaticClass()),1);
  for (TActorIterator<AAlchemyWall> It(World); It; ++It)
  {
    TestTrue(TEXT("Double width"),It->GetActorScale3D().X==2.);
    It->Destroy();
  }
  TestFalse(TEXT("Release clears ground preview"),Player->TouchPreview->IsVisible());
  Clap();
  Settle(FistL,DownR);
  Step({},Open,.1f);
  TestEqual(TEXT("Short tracking loss still allows counter wall"),Count(AAlchemyWall::StaticClass()),1);
  for (TActorIterator<AAlchemyWall> It(World); It; ++It)
  {
    TestTrue(TEXT("Regular cover footprint"),It->GetActorScale3D().Equals(FVector::OneVector));
    It->Destroy();
  }
  // Deliberately open the punching hand early, while still well above the floor.
  // A sustained palm pair would normally replace Counter Wall with Great Wall.
  for (int32 Side=0; Side<2; ++Side)
  {
    Clap();
    Settle(Side==0 ? FistL : DownL,Side==0 ? DownR : FistR);
    const auto Lower=[&](double Height,Pose Sign,bool HidePartner)
    {
      const Input Moving=Hand(FVector(65,Side==0 ? -25 : 25,Height),Sign);
      const Input Other=HidePartner ? Input{} : (Side==0 ? DownR : DownL);
      Step(Side==0 ? Moving : Other,Side==0 ? Other : Moving,.02f);
    };
    for (int32 I=1; I<=80; ++I)
      Lower(100.-1.15*I,I<10 ? Pose::Break : Pose::Create,I>51 && I<74);
    TestTrue(TEXT("Slow reach retains the original sign and wall despite occlusion"),
        Ready(R::CounterWall) && Color(Side).R>.95 && Color(Side).G<.1);
    Lower(1.,Pose::Create,false);
    TestEqual(TEXT("One wall on actual floor contact"),Count(AAlchemyWall::StaticClass()),1);
    for (TActorIterator<AAlchemyWall> It(World); It; ++It)
    {
      TestTrue(TEXT("Opening the hand during descent never casts Great Wall"),It->GetActorScale3D().Equals(FVector::OneVector));
      It->Destroy();
    }
  }
  const Input Low=Hand(FVector(45,25,36),Pose::Create);
  Clap();
  Settle(DownL,FistR);
  const float InnerBase=Glow(0), OuterBase=Glow(2);
  Settle(DownL,Low,.9f);
  for (int32 I=0; I<2; ++I)
    TestTrue(TEXT("Both hands glow throughout floor hold"),Glow(I)>InnerBase && Glow(I+2)>OuterBase);
  TestTrue(TEXT("Counter survives pause near floor"),Ready(R::CounterWall));
  Settle(DownL,DownR,.6f);
  TestTrue(TEXT("Lifting the hand allows a new recipe"),Ready(R::GreatWall));
  Clap();
  Settle(DownL,FistR);
  Settle(DownL,Low,1.f);
  const float FloorBright=Glow(0);
  Settle(DownL,Low,.55f);
  TestTrue(TEXT("Floor glow eases down before expiry"),Ready(R::CounterWall) && Glow(0)>InnerBase && Glow(0)<FloorBright);
  Settle(DownL,Low,.95f);
  TestTrue(TEXT("Glow clears after expiry"),FMath::IsNearlyEqual(Glow(0),InnerBase) && FMath::IsNearlyEqual(Glow(2),OuterBase));
  TestTrue(TEXT("A stationary low hand can reselect after expiry"),Ready(R::GreatWall));
  Clap();
  Settle(DownL,FistR);
  Settle(DownL,Low,.35f);
  Settle(Point,Low,.4f);
  TestFalse(TEXT("Point still cancels a reach"),Player->bWallReady);
  TestEqual(TEXT("No cast on timeout or lift"),Count(AAlchemyWall::StaticClass()),0);
  TestTrue(TEXT("Floor survives"),Floor->IsQueryCollisionEnabled());
  const Pose Three=Player->ReadPose(FVector4(1.1,1.1,1.,.48));
  TestTrue(TEXT("Index middle ring selects prison"),Three==Pose::Prison);
  for (int32 Mode=0; Mode<4; ++Mode)
  {
    auto* Victim=World->SpawnActor<AFireSentry>(FVector(500,0,135),FRotator::ZeroRotator);
    Clap();
    const Input Bind=Hand(Select.Palm,Three);
    Settle(Bind,DownR);
    TestTrue(TEXT("Green prison pair"),Ready(R::StonePrison) && Color(2).G>.95);
    Step(Bind,Open);
    TestEqual(TEXT("One travelling wave"),Count(AWallSpike::StaticClass()),1);
    TestFalse(TEXT("Capture waits for wave"),Victim->IsImprisoned());
    for (TActorIterator<AWallSpike> It(World); It; ++It) It->Tick(1.f);
    auto* Cage=Victim->GetPrison();
    if (!TestNotNull(TEXT("Captured at feet"),Cage)) break;
    Cage->Tick(.45f);
    Victim->Rush();
    const float Delay=Victim->UntilShot;
    Victim->Tick(.2f);
    TestTrue(TEXT("No rush or firing countdown in prison"),!Victim->IsRushing() && Victim->UntilShot==Delay);
    FHitResult Shell;
    TestTrue(TEXT("Solid shell"),World->LineTraceSingleByChannel(Shell,FVector(360,0,95),
        FVector(500,0,95),ECC_Visibility) && Shell.GetActor()==Cage);
    if (Mode==0)
    {
      Cage->Tick(12.f);
      Victim->Rush();
      TestTrue(TEXT("Expiry releases without defeat"),!Victim->IsImprisoned() && Victim->IsRushing());
    }
    else if (Mode==1)
    {
      for (int32 I=0; I<6; ++I)
        Step(Idle,Hand(FVector(426+I*5,0,100),Pose::Break),.02f);
      TestTrue(TEXT("Unarmed punch frees and launches"),Victim->IsDefeated() && Victim->StoneStop>0.f);
      Victim->Tick(.15f);
      TestTrue(TEXT("Prison punch enables wall pin"),Victim->SlamWindow>0.f);
    }
    else
    {
      const FVector From(350,0,Mode==2 ? 100 : 160);
      auto* Shot=World->SpawnActor<ASnapFireball>(From,FRotator::ZeroRotator);
      Shot->EnableSnapArc();
      Shot->Tick(.1f);
      TestTrue(TEXT("Shell or head snap explodes prison"),Victim->IsDefeated() && Shot->IsActorBeingDestroyed());
    }
    TestTrue(TEXT("No lingering prison"),!Victim->IsImprisoned() && !IsValid(Cage));
    Victim->Destroy();
  }
  auto* Side=World->SpawnActor<AActor>();
  auto* Surface=NewObject<UStaticMeshComponent>(Side);
  Side->SetRootComponent(Surface);
  Surface->SetStaticMesh(Floor->GetStaticMesh());
  Surface->SetCollisionProfileName(TEXT("BlockAll"));
  Surface->SetWorldTransform(FTransform(FQuat::Identity,FVector(500,-115,120),FVector(16,1,3)));
  Surface->RegisterComponent();
  auto* WallTarget=World->SpawnActor<AFireSentry>(FVector(600,150,135),FRotator::ZeroRotator);
  Clap();
  Settle(Select,DownR);
  Clap();
  TestTrue(TEXT("Clapping again clears recipe and stays armed"),Player->bWallReady && !Player->Combination.Preview);
  Settle(Select,DownR);
  const int32 Breaks=Count(AAlchemyBreak::StaticClass());
  Settle(Hand(FVector(45,-49,115),Pose::Create),DownR,.8f);
  for (int32 I=0; I<2; ++I)
    TestTrue(TEXT("Both hands glow throughout wall hold"),Glow(I)>InnerBase && Glow(I+2)>OuterBase);
  const float WallBright=Glow(3);
  Settle(Hand(FVector(45,-49,115),Pose::Create),DownR,.75f);
  TestTrue(TEXT("Wall glow eases down before expiry"),Glow(3)>OuterBase && Glow(3)<WallBright);
  TestTrue(TEXT("Wall reach retains the mixed pair"),Ready(R::StoneWave));
  Settle(Hand(Select.Palm,Pose::Create),DownR,.65f);
  TestTrue(TEXT("Withdrawal clears glow"),FMath::IsNearlyEqual(Glow(1),InnerBase) && FMath::IsNearlyEqual(Glow(3),OuterBase));
  TestTrue(TEXT("Withdrawing from the wall allows reselection"),Ready(R::GreatWall));
  Clap();
  Settle(Select,DownR);
  for (int32 I=1; I<=70; ++I)
    Step(Hand(FVector(45,-25.-.5*I,115),I<24 ? Pose::Attack : Pose::Create),
         I>30 && I<55 ? Input{} : DownR,.02f);
  TestTrue(TEXT("Slow wall reach survives hand opening and missing partner"),Ready(R::StoneWave));
  Step(WallPalm,DownR,.02f);
  TestTrue(TEXT("Open palm casts the retained wall attack"),Count(AWallSpike::StaticClass())>0);
  TestEqual(TEXT("No cover instead of attack"),Count(AAlchemyWall::StaticClass()),0);
  TestEqual(TEXT("No dismantling"),Count(AAlchemyBreak::StaticClass()),Breaks);
  TestTrue(TEXT("Cast spent once"),!Player->bWallReady && !Player->Combination.Preview);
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
  Settle(FistL,DownR);
  Step(FistL,WallPalm);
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
  Settle(Select,DownR);
  TestTrue(TEXT("Paired wave after counter needs no new clap"),Ready(R::StoneWave));
  Step(Hand(WallPalm.Palm,Pose::Break),DownR,.03f);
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
  auto* Enemy=World->SpawnActor<AFireSentry>(FVector(600,0,135),FRotator::ZeroRotator);
  Clap();
  Settle(DownL,Select);
  Step(DownL,Hand(Open.Palm,Pose::Attack));
  TestTrue(TEXT("Two finger cast"),Count(AWallSpike::StaticClass())>0);
  for (TActorIterator<AWallSpike> It(World); It; ++It) It->Tick(1.f);
  TestTrue(TEXT("Pillars hit"),Enemy->IsDefeated());
  TestEqual(TEXT("Pillars never make cover wall"),Count(AAlchemyWall::StaticClass()),0);
  for (TActorIterator<AWallSpike> It(World); It; ++It) It->Destroy();
  Enemy->Destroy();
  const auto CheckStrike=[&](Pose A,Pose B,R Spell,bool Wall=false)
  {
    auto* First=World->SpawnActor<AFireSentry>(FVector(480,0,135),FRotator::ZeroRotator);
    auto* Second=World->SpawnActor<AFireSentry>(FVector(810,0,135),FRotator::ZeroRotator);
    auto* Behind=World->SpawnActor<AFireSentry>(FVector(-210,0,135),FRotator::ZeroRotator);
    Clap();
    const Input Left=Hand(DownL.Palm,A);
    Settle(Left,Hand(DownR.Palm,B));
    TestTrue(TEXT("New pair confirmed"),Ready(Spell));
    if (Wall)
    {
      Settle(Hand(FVector(45,-48,115),Pose::Create),Hand(DownR.Palm,Pose::Create),.8f);
      TestTrue(TEXT("Wall reach preserves the technique"),Ready(Spell));
      Step(WallPalm,DownR);
    }
    else Step(Left,Hand(Open.Palm,B));
    const bool Group=Spell==R::GrandPrison;
    TestEqual(TEXT("Expected strike sites"),Count(AStoneTechnique::StaticClass()),Group ? 2 : 1);
    TestFalse(TEXT("No premature impact"),First->IsDefeated());
    for (TActorIterator<AStoneTechnique> It(World); It; ++It)
    {
      TestTrue(TEXT("Technique audio loaded"),It->HasAudio());
      for (int32 J=0; J<60 && IsValid(*It); ++J) It->Tick(.02f);
    }
    TestEqual(TEXT("Short-lived visuals expire"),Count(AStoneTechnique::StaticClass()),0);
    TestTrue(TEXT("Primary target struck"),Group ? First->IsImprisoned() : First->IsDefeated());
    TestTrue(TEXT("Only spear and grand prison reach second enemy"),Group ? Second->IsImprisoned() :
        Second->IsDefeated()==(Spell==R::StoneSpear && !Wall));
    TestFalse(TEXT("Rear target untouched"),Behind->IsImprisoned() || Behind->IsDefeated());
    for (TActorIterator<AStonePrison> It(World); It; ++It) It->Destroy();
    First->Destroy();
    Second->Destroy();
    Behind->Destroy();
  };
  CheckStrike(Pose::Attack,Pose::Break,R::StoneSpear);
  CheckStrike(Three,Pose::Break,R::StoneGolem);
  CheckStrike(Three,Pose::Attack,R::StoneGuillotine);
  CheckStrike(Three,Three,R::GrandPrison);
  CheckStrike(Pose::Break,Pose::Attack,R::StoneSpear,true);
  CheckStrike(Pose::Break,Three,R::StoneGolem,true);
  CheckStrike(Pose::Attack,Three,R::StoneGuillotine,true);
  CheckStrike(Three,Three,R::GrandPrison,true);
  Side->Destroy();
  auto* NearEnemy=World->SpawnActor<AFireSentry>(FVector(360,0,135),FRotator::ZeroRotator);
  auto* FarEnemy=World->SpawnActor<AFireSentry>(FVector(800,0,135),FRotator::ZeroRotator);
  Clap();
  Settle(FistL,FistR);
  Step(FistL,Hand(Open.Palm,Pose::Break));
  TestEqual(TEXT("One shockwave"),Count(AFinisherWave::StaticClass()),1);
  for (TActorIterator<AFinisherWave> It(World); It; ++It) It->Tick(.8f);
  TestTrue(TEXT("Quake has local range"),NearEnemy->IsDefeated() && !FarEnemy->IsDefeated());
  NearEnemy->Destroy();
  FarEnemy->Destroy();
  auto* ForestTarget=World->SpawnActor<AFireSentry>(FVector(500,0,135),FRotator::ZeroRotator);
  Clap();
  const Input VRight=Hand(DownR.Palm,Pose::Attack);
  Settle(Select,VRight);
  Step(Select,Hand(Open.Palm,Pose::Attack));
  TestEqual(TEXT("Nine forest sites"),Count(AWallSpike::StaticClass()),9);
  for (TActorIterator<AWallSpike> It(World); It; ++It)
  {
    It->Tick(.9f);
    TestTrue(TEXT("Thorns have solid collision"),It->IsSolid());
  }
  TestTrue(TEXT("Forest reaches target"),ForestTarget->IsDefeated());
  auto* Shot=World->SpawnActor<ASnapFireball>(FVector(200,0,60),FRotator::ZeroRotator);
  Shot->EnableSnapArc();
  Shot->Tick(.15f);
  TestEqual(TEXT("One thorn explodes on snap"),Count(AWallSpike::StaticClass()),8);
  for (int32 I=0; I<5; ++I)
    for (TActorIterator<AWallSpike> It(World); It; ++It) It->Tick(.18f);
  TestEqual(TEXT("Chain clears entire forest"),Count(AWallSpike::StaticClass()),0);
  Clap();
  Step({}, {},5.1f);
  TestFalse(TEXT("Timeout unlocks locomotion"),Player->bWallReady);
  Player->bPouchOpen=true;
  Clap();
  TestFalse(TEXT("Pouch prevents clap"),Player->bWallReady);
  if (FParse::Param(FCommandLine::Get(),TEXT("RecipeCapture")) && FApp::CanEverRender())
  {
    Player->bPouchOpen=false;
    Clap();
    Settle(Select,DownR);
    // An automation scene capture has no local player view owner.
    for (auto& Part : Player->CastRings) Part->SetOnlyOwnerSee(false);
    for (auto& Part : Player->CastLinks) Part->SetOnlyOwnerSee(false);
    Player->RecipeLabel->SetOnlyOwnerSee(false);
    auto* Sun=NewObject<UDirectionalLightComponent>(Ground);
    Sun->SetWorldRotation(FRotator(-50,0,0));
    Sun->SetIntensity(2.f);
    Sun->SetCastShadows(false);
    Sun->RegisterComponent();
    for (auto& Part : Player->CastRings) Part->GetMaterial(0)->EnsureIsComplete();
    for (auto& Part : Player->CastLinks) Part->GetMaterial(0)->EnsureIsComplete();
    Player->RecipeLabel->GetMaterial(0)->EnsureIsComplete();
    FAssetCompilingManager::Get().FinishAllCompilation();
    auto* Inspect=NewObject<USceneCaptureComponent2D>(Player);
    Inspect->bCaptureEveryFrame=false;
    Inspect->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    for (auto& Part : Player->CastRings) Inspect->ShowOnlyComponent(Part.Get());
    for (auto& Part : Player->CastLinks) Inspect->ShowOnlyComponent(Part.Get());
    Inspect->ShowOnlyComponent(Player->RecipeLabel.Get());
    Inspect->bCaptureOnMovement=false;
    Inspect->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Inspect->FOVAngle=83.f;
    Inspect->TextureTarget=UKismetRenderingLibrary::CreateRenderTarget2D(World,960,540,RTF_RGBA8);
    Inspect->RegisterComponent();
    const FVector Eye=View->GetComponentLocation();
    AddInfo(FString::Printf(TEXT("Preview camera %s rings %s / %s"),*Eye.ToString(),
        *Player->CastRings[0]->GetComponentLocation().ToString(),*Player->CastRings[1]->GetComponentLocation().ToString()));
    Inspect->SetWorldLocationAndRotation(Eye,((Select.Palm+DownR.Palm)*.5-Eye).Rotation());
    // Allow the editor to finalize the material proxies before reading the frame.
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([World,Inspect,Frame=0]() mutable
    {
      World->SendAllEndOfFrameUpdates();
      if (++Frame<20) return false;
      Inspect->CaptureScene();
      UKismetRenderingLibrary::ExportRenderTarget(World,Inspect->TextureTarget,FPaths::ProjectSavedDir(),TEXT("Combination.png"));
      GEngine->DestroyWorldContext(World);
      World->DestroyWorld(false);
      return true;
    }));
    return true;
  }
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
