#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyBreak.h"
#include "StoneTechnique.h"
#include "BigBlast.h"
#include "AlchemyWall.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "AssetCompilingManager.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"
#include "FireSentry.h"
#include "IsdkSamplePawnClass.h"
#include "Misc/AutomationTest.h"
#include "PillarBurst.h"
#include "StonePrison.h"
#include "VRMannequin.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWallPunchTest,"Alchemy.Combat.WallPunch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWallPunchTest::RunTest(const FString&)
{
  using FPawn = AIsdkSamplePawnClass;
  using FHand = FPawn::FCastHand;
  auto Fist = [](FVector P) { return FHand{true,P,P,P,P,FPawn::ECastPose::Break}; };
  FPawn::FPunchMotion Motion;
  Motion.Sample(Fist({10,0,0}),FVector::ZeroVector,.02f);
  Motion.Sample(Fist({16,0,0}),FVector(6,0,0),.02f);
  TestTrue(TEXT("Locomotion removed"),Motion.Into(-FVector::ForwardVector).IsZero());
  Motion.Sample({},FVector::ZeroVector,.02f);
  Motion.Sample(Fist({50,0,0}),FVector::ZeroVector,.02f);
  TestTrue(TEXT("No strike after tracking gap"),Motion.Into(-FVector::ForwardVector).IsZero());
  Motion.Sample(Fist({45,0,0}),FVector::ZeroVector,.02f);
  TestTrue(TEXT("Pullback ignored"),Motion.Into(-FVector::ForwardVector).IsZero());

  double PreviousSpeed = 0.;
  float PreviousStop = 0.f;
  for (const double Speed : {110.,320.})
  {
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Player = World->SpawnActor<FPawn>();
    auto* View = NewObject<UCameraComponent>(Player);
    Player->SetRootComponent(View);
    View->SetWorldLocation(FVector(0,0,160));
    View->RegisterComponent();
    FActorSpawnParameters Params;
    Params.Owner = Player;
    const FQuat Rotation = AAlchemyWall::PlacementRotation(FVector::UpVector,FQuat::Identity);
    auto* Wall = World->SpawnActor<AAlchemyWall>(FVector(70,0,0),Rotation.Rotator(),Params);
    Wall->Tick(.4f);
    const double Side = Speed>200. ? 1. : -1.;
    const FVector Aim = FVector(1.,Side*.5,0).GetSafeNormal();
    auto* Shooter = World->SpawnActor<AFireSentry>(FVector(560,0,135),FRotator::ZeroRotator,Params);
    auto* Target = World->SpawnActor<AFireSentry>(FVector(560,Side*250,135),FRotator::ZeroRotator,Params);
    if (Speed>200.) Wall->AbsorbShot(Shooter);
    const int32 Index = Speed>200. ? 1 : 0;
    FHand Hands[2];
    for (int32 I=4; I>=0 && IsValid(Wall); --I)
    {
      Hands[Index] = Fist(FVector(53.,0,135)-Aim*Speed*.02*I);
      Player->ProcessCasting(Hands,.02f);
    }
    TestTrue(TEXT("Wall remains solid at contact"),IsValid(Wall));
    Player->ProcessCasting(Hands,.01f);
    int32 Bursts = 0;
    for (TActorIterator<AAlchemyBreak> It(World); It; ++It)
    {
      if (!It->bPunched) continue;
      ++Bursts;
      const float Hold = It->HitStop;
      TestTrue(TEXT("Shorter hold for lighter punch"),Hold>=.045f && Hold<=.0851f && Hold>PreviousStop);
      PreviousStop = Hold;
      It->Tick(Hold-.005f);
      FHitResult Cover;
      TestTrue(TEXT("Still blocks during hit stop"),World->LineTraceSingleByChannel(Cover,
          FVector(0,0,135),FVector(130,0,135),ECC_Visibility,FCollisionQueryParams(NAME_None,false,Player))
          && Cover.GetActor()==Wall);
      TestTrue(TEXT("No premature stones"),It->Stones.IsEmpty());
      It->Tick(.015f);
      TestFalse(TEXT("Slab fractures on release"),IsValid(Wall));
      if (!TestEqual(TEXT("One directional spray"),It->Velocities.Num(),7)) continue;
      const FVector Travel = It->Stones[3]->GetComponentLocation()-It->GetActorLocation();
      TestTrue(TEXT("Only residual frame moves rock"),Travel.Equals(It->Velocities[3]*.01,.01));
      TestTrue(TEXT("Center stone follows fist"),It->Velocities[3].GetSafeNormal().Equals(Aim,.001));
      for (int32 I=0; I<32; ++I) It->Tick(.02f);
    }
    TestEqual(TEXT("Repeated fist contact cannot duplicate release"),Bursts,1);
    TestFalse(TEXT("No forced auto return"),Shooter->IsDefeated());
    TestTrue(TEXT("Off-axis sentry launched"),Target->IsDefeated());
    if (auto* Body = Target->FindComponentByClass<USkeletalMeshComponent>())
    {
      const float Pause = Target->StoneStop;
      TestTrue(TEXT("Victim pause scales with speed"),Speed>200. ? Pause>.09f : Pause>=.065f && Pause<.08f);
      Target->Tick(Pause-.005f);
      TestFalse(TEXT("Flinch before physics"),Body->IsVisible());
      Target->Tick(.01f);
      TestTrue(TEXT("Body released after hold"),Body->IsVisible());
      const FVector V = Body->GetPhysicsLinearVelocity(TEXT("pelvis"));
      TestTrue(TEXT("Forward and upward"),V.Z>250. && V.Y*Side>300.);
      TestTrue(TEXT("Punch speed drives launch speed"),V.Size2D()>PreviousSpeed+350.);
      PreviousSpeed = V.Size2D();
    }
    else AddError(TEXT("Missing ragdoll"));
    int32 Dust = 0;
    for (TActorIterator<APillarBurst> It(World); It; ++It) Dust+=It->CountDust();
    TestEqual(TEXT("Dust at both impacts"),Dust,8);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
  }
  return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPrisonSlamTest,"Alchemy.Combat.PrisonSlam",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPrisonSlamTest::RunTest(const FString&)
{
  UWorld::InitializationValues Init;
  Init.CreatePhysicsScene(true).ShouldSimulatePhysics(true).EnableTraceCollision(true)
      .CreateNavigation(false).CreateAISystem(false);
  UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  World->InitializeActorsForPlay(FURL());
  World->BeginPlay();
  World->GetWorldSettings()->NotifyBeginPlay();
  auto* Tunnel=World->SpawnActor<AActor>();
  auto* Panel=NewObject<UStaticMeshComponent>(Tunnel);
  Tunnel->SetRootComponent(Panel);
  Panel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/FMATunnel/SM_FT_Wall.SM_FT_Wall")));
  Panel->SetCollisionProfileName(TEXT("BlockAll"));
  Panel->SetWorldTransform(FTransform(FRotator(0,-90,0),FVector(-100,400,0)));
  Panel->RegisterComponent();
  auto* Victim=World->SpawnActor<AFireSentry>(FVector(0,0,135),FRotator(0,180,0));
  auto* Cage=AStonePrison::Capture(*Tunnel,*Victim,FVector::ZeroVector);
  if (TestNotNull(TEXT("Prison raised"),Cage))
  {
    Cage->Tick(.5f);
    Victim->Tick(.1f);
    FHitResult Hit;
    TestTrue(TEXT("Contact on front slab"),World->LineTraceSingleByChannel(Hit,FVector(-90,0,100),
        FVector(0,0,100),ECC_Visibility) && Hit.GetActor()==Cage);
    Cage->Shatter(Hit,FVector(280,0,0));
  }
  ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,World,Victim,Panel,Frame=0]() mutable
  {
    World->Tick(LEVELTICK_All,.015f);
    ++Frame;
    if (Frame==42)
    {
      TestTrue(TEXT("Prisoner dents the real tunnel panel"),!Panel->IsVisible() && Panel->IsQueryCollisionEnabled());
      TestTrue(TEXT("Held in the impact pose"),Victim->FindComponentByClass<UVRMannequin>()->IsVisible());
    }
    if (Frame<115) return false;
    auto* Body=Victim->FindComponentByClass<USkeletalMeshComponent>();
    TestTrue(TEXT("Prisoner drops back into ragdoll"),Body->IsVisible() && Body->IsSimulatingPhysics(TEXT("pelvis")));
    World->EndPlay(EEndPlayReason::Quit);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
  }));
  return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FWallGolemTest,"Alchemy.Combat.WallGolem",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FWallGolemTest::GetTests(TArray<FString>& Names,TArray<FString>& Commands) const
{
  Names.Add(TEXT("Drop"));
  Commands.Add(TEXT("Drop"));
  Names.Add(TEXT("Snap"));
  Commands.Add(TEXT("Snap"));
  Names.Add(TEXT("LongSnap"));
  Commands.Add(TEXT("LongSnap"));
}

bool FWallGolemTest::RunTest(const FString& Parameter)
{
  UWorld::InitializationValues Init;
  Init.CreatePhysicsScene(true).ShouldSimulatePhysics(true).EnableTraceCollision(true)
      .CreateNavigation(false).CreateAISystem(false);
  UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  World->InitializeActorsForPlay(FURL());
  World->BeginPlay();
  World->GetWorldSettings()->NotifyBeginPlay();
  auto Surface=[&](UStaticMesh* Mesh,FTransform T)
  {
    auto* Owner=World->SpawnActor<AActor>();
    auto* Part=NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Part);
    Part->SetStaticMesh(Mesh);
    Part->SetCollisionProfileName(TEXT("BlockAll"));
    Part->SetWorldTransform(T);
    Part->RegisterComponent();
    return Part;
  };
  auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
  Surface(Cube,FTransform(FQuat::Identity,FVector(0,0,-50),FVector(24,24,1)));
  Surface(Cube,FTransform(FQuat::Identity,FVector(-350,0,150),FVector(1,24,3)));
  auto* Panel=Surface(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/FMATunnel/SM_FT_Wall.SM_FT_Wall")),
      FTransform(FRotator(0,-90,0),FVector(-100,400,0)));
  auto* Victim=World->SpawnActor<AFireSentry>(FVector(0,0,135),FRotator(0,180,0));
  auto* Caster=World->SpawnActor<AIsdkSamplePawnClass>(FVector(-240,-400,0),FRotator::ZeroRotator);
  Caster->SetActorTickEnabled(false);
  Victim->SetOwner(Caster);
  Caster->Sentries.Add(Victim);
  auto* View=NewObject<UCameraComponent>(Caster);
  View->SetWorldLocation(FVector(-240,Parameter==TEXT("LongSnap") ? -990 : -400,165));
  View->RegisterComponent();
  const bool Snap=Parameter!=TEXT("Drop");
  FHitResult Touch;
  TestTrue(TEXT("Left wall touched"),World->LineTraceSingleByChannel(Touch,FVector(-230,-400,120),
      FVector(-330,-400,120),ECC_Visibility));
  const auto* Recipe=FAlchemyRecipe::Resolve(EAlchemyPose::Break,EAlchemyPose::Prison);
  TestTrue(TEXT("Wall fist cast"),Recipe && AStoneTechnique::CastAt(*Caster,*Recipe,Touch,
      FVector(-240,-400,165),FVector::RightVector));
  ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,World,Victim,Panel,Caster,View,Snap,Frame=0,Point=FVector::ZeroVector]() mutable
  {
    World->Tick(LEVELTICK_All,.015f);
    ++Frame;
    if (!IsValid(Victim)) { AddError(TEXT("Golem target removed before slam")); return true; }
    if (Frame==12) TestFalse(TEXT("No hit during windup"),Victim->IsDefeated());
    if (Frame==66)
    {
      TestTrue(TEXT("Opposite tunnel panel dented"),!Panel->IsVisible() && Panel->IsQueryCollisionEnabled());
      TestTrue(TEXT("Golem victim pinned"),Victim->FindComponentByClass<UVRMannequin>()->IsVisible());
    }
    if (Frame==116)
    {
      TestTrue(TEXT("Pinned torso remains targetable"),Victim->GetPinnedSnapPoint(Point));
      if (Snap)
      {
        View->SetWorldRotation((Point-View->GetComponentLocation()).Rotation()+FRotator(0,9,0));
        TestTrue(TEXT("Single assisted snap"),Caster->TrySnap(View->GetComponentLocation()+FVector(40,20,-25),false));
      }
    }
    if (Snap && Frame==162)
    {
      int32 Blasts=0;
      for (TActorIterator<ABigBlast> It(World); It; ++It)
      {
        ++Blasts;
        TestTrue(TEXT("Blast at embedded torso"),FVector::Dist(Point,It->GetActorLocation())<5.);
      }
      TestEqual(TEXT("One wall finisher"),Blasts,1);
      TestTrue(TEXT("Blast ejects ragdoll"),Victim->FindComponentByClass<USkeletalMeshComponent>()->IsVisible());
    }
    if (Frame<195) return false;
    TestFalse(TEXT("No target after release"),Victim->GetPinnedSnapPoint(Point));
    auto* Body=Victim->FindComponentByClass<USkeletalMeshComponent>();
    TestTrue(TEXT("Golem victim drops"),Body->IsVisible() && Body->IsSimulatingPhysics(TEXT("pelvis")));
    World->EndPlay(EEndPlayReason::Quit);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
  }));
  return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoneSlamTest,"Alchemy.Combat.StoneSlam",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoneSlamTest::RunTest(const FString&)
{
  UWorld::InitializationValues Init;
  Init.CreatePhysicsScene(true).ShouldSimulatePhysics(true).EnableTraceCollision(true)
      .CreateNavigation(false).CreateAISystem(false);
  UWorld* World = UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,
      ERHIFeatureLevel::Num,&Init);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  World->InitializeActorsForPlay(FURL());
  World->BeginPlay();
  World->GetWorldSettings()->NotifyBeginPlay();
  auto AddBox = [&](FVector Position,FVector Scale)
  {
    auto* Actor = World->SpawnActor<AActor>();
    auto* Box = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Box);
    Box->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->SetWorldTransform(FTransform(FQuat::Identity,Position,Scale));
    Box->RegisterComponent();
  };
  AddBox(FVector(0,0,-50),FVector(32,32,1));
  auto* Tunnel = World->SpawnActor<AActor>();
  auto* Panel = NewObject<UStaticMeshComponent>(Tunnel);
  Tunnel->SetRootComponent(Panel);
  Panel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/FMATunnel/SM_FT_Wall.SM_FT_Wall")));
  Panel->SetCollisionProfileName(TEXT("BlockAll"));
  Panel->SetWorldTransform(FTransform(FRotator(0,-90,0),FVector(-100,400,0)));
  Panel->RegisterComponent();
  auto* Victim = World->SpawnActor<AFireSentry>(FVector(0,0,135),FRotator(0,180,0));
  Victim->KnockAway(FVector(2100,0,0),AFireSentry::ELaunch::Punch);
  USceneCaptureComponent2D* Inspect = nullptr;
  if (FParse::Param(FCommandLine::Get(),TEXT("SlamCapture")) && FApp::CanEverRender())
  {
    auto* Relief = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/FMATunnel/M_FT_WallDent.M_FT_WallDent"));
    if (Relief) Relief->EnsureIsComplete();
    FAssetCompilingManager::Get().FinishAllCompilation();
    auto* Sun = NewObject<UDirectionalLightComponent>(Tunnel);
    Sun->SetWorldRotation(FRotator(-32,28,0));
    Sun->SetIntensity(2.f);
    Sun->SetCastShadows(false);
    Sun->RegisterComponent();
    auto* Light = NewObject<UPointLightComponent>(Tunnel);
    Light->SetWorldLocation(FVector(100,-160,315));
    Light->SetIntensity(18000.f);
    Light->SetAttenuationRadius(750.f);
    Light->RegisterComponent();
    Inspect = NewObject<USceneCaptureComponent2D>(Tunnel);
    Inspect->bCaptureEveryFrame = false;
    Inspect->bCaptureOnMovement = false;
    Inspect->CaptureSource = SCS_FinalColorLDR;
    Inspect->FOVAngle = 58.f;
    Inspect->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(World,960,720,RTF_RGBA8);
    Inspect->RegisterComponent();
  }
  // Unreal schedules each tick function once per engine frame.
  ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,World,Victim,Panel,Inspect,Frame=0,PinHeight=0.]() mutable
  {
    World->Tick(LEVELTICK_All,.015f);
    ++Frame;
    if (Frame==4) TestFalse(TEXT("No marks at initial contact"),bool(TActorIterator<AAlchemyBreak>(World)));
    if (Frame<40) return false;
    auto* Body = Victim->FindComponentByClass<USkeletalMeshComponent>();
    auto* Pose = Victim->FindComponentByClass<UVRMannequin>();
    if (Inspect && (Frame==58 || Frame==105))
    {
      const FVector Eye(42,-115,PinHeight+28.);
      Inspect->SetWorldLocationAndRotation(Eye,(FVector(300,0,PinHeight)-Eye).Rotation());
      World->SendAllEndOfFrameUpdates();
      Inspect->CaptureScene();
      UKismetRenderingLibrary::ExportRenderTarget(World,Inspect->TextureTarget,FPaths::ProjectSavedDir(),
          FString::Printf(TEXT("Slam%d.png"),Frame));
    }
    if (Frame==55)
      TestTrue(TEXT("Pose held at wall"),FMath::Abs(Pose->GetBoneLocation(TEXT("pelvis")).Z-PinHeight)<1.);
    if (Frame==115)
    {
      TestTrue(TEXT("Released into physics"),Body->IsVisible() && Body->IsSimulatingPhysics(TEXT("pelvis")));
      TestTrue(TEXT("Falls under gravity"),Body->GetBoneLocation(TEXT("pelvis")).Z<PinHeight-30.);
      for (TActorIterator<AAlchemyBreak> It(World); It; ++It) It->Destroy();
      TestTrue(TEXT("Panel restored"),Panel->IsVisible());
      World->EndPlay(EEndPlayReason::Quit);
      GEngine->DestroyWorldContext(World);
      World->DestroyWorld(false);
      return true;
    }
    if (Frame!=40) return false;
    PinHeight = Pose->GetBoneLocation(TEXT("pelvis")).Z;
    const FVector Torso = (Pose->GetBoneLocation(TEXT("pelvis"))+Pose->GetBoneLocation(TEXT("spine_03")))*.5;
    AddInfo(FString::Printf(TEXT("Pinned torso %s head %s"),*Torso.ToString(),
        *Pose->GetBoneLocation(TEXT("head")).ToString()));
    TestTrue(TEXT("Torso inset into contact plane"),FMath::Abs(Torso.X-300.)<10.);
    TestTrue(TEXT("Head clears the recessed surface"),Pose->GetBoneLocation(TEXT("head")).X<312.);
    TestTrue(TEXT("Held pose visible"),Pose->IsVisible() && !Body->IsVisible());
    TestTrue(TEXT("Original hidden but solid"),!Panel->IsVisible() && Panel->IsQueryCollisionEnabled());
    bool bDeformed = false;
    int32 Scars=0, Dust=0, Chips=0;
    for (TActorIterator<AAlchemyBreak> It(World); It; ++It)
    {
      ++Scars;
      TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
      for (auto* Mesh : Parts)
      {
        if (!Mesh->GetStaticMesh() || Mesh->GetStaticMesh()->GetFName()!=TEXT("SM_FT_WallDent")) continue;
        auto* Mat = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
        bDeformed = Mat && Mat->K2_GetScalarParameterValue(TEXT("DentDepth"))>20.f &&
            !Mesh->IsCollisionEnabled();
      }
      TestTrue(TEXT("Scar on actual wall face"),FMath::Abs(It->GetActorLocation().X-300.)<5.);
      TestTrue(TEXT("Cracks face the incoming body"),It->GetActorUpVector().X<-.95);
      auto* Lines = It->FindComponentByClass<UInstancedStaticMeshComponent>();
      TestTrue(TEXT("Branching cracks"),Lines && Lines->GetInstanceCount()==55);
    }
    for (TActorIterator<APillarBurst> It(World); It; ++It) Dust+=It->CountDust();
    for (TActorIterator<AActor> It(World); It; ++It)
    {
      TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
      for (auto* Mesh : Meshes)
        if (Mesh->GetCollisionEnabled()==ECollisionEnabled::PhysicsOnly) ++Chips;
    }
    TestEqual(TEXT("One slam despite multiple bones"),Scars,1);
    TestEqual(TEXT("Wall dust"),Dust,8);
    TestEqual(TEXT("Loose stone chips"),Chips,14);
    TestTrue(TEXT("Recess material and mesh"),bDeformed);
    return false;
  }));
  return true;
}
#endif
