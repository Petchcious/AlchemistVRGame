#if WITH_DEV_AUTOMATION_TESTS
#include "IsdkSamplePawnClass.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/World.h"
#include "FireSentry.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "SnapFireball.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunnelWavesTest, "Alchemy.Combat.TunnelWaves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTunnelWavesTest::RunTest(const FString&)
{
  using Phase = AIsdkSamplePawnClass::EWavePhase;
  UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
  auto* Player = World->SpawnActor<AIsdkSamplePawnClass>();
  auto* View = NewObject<UCameraComponent>(Player);
  Player->SetRootComponent(View);
  View->SetWorldLocation(FVector(0,0,165));
  View->RegisterComponent();
  Player->HealthLabel = NewObject<UTextRenderComponent>(Player);
  Player->HealthLabel->SetupAttachment(View);
  Player->HealthLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Player->HealthLabel->RegisterComponent();
  Player->WavePhase = Phase::Ready;
  auto Step = [&](float Dt){ Player->UpdateTraining(View,Dt); };
  auto Damage = [&](float Amount){ return UGameplayStatics::ApplyDamage(Player,Amount,nullptr,nullptr,nullptr); };
  Step(.1f);
  TestTrue(TEXT("No floor waits instead of winning"),Player->WavePhase==Phase::Ready && Player->Sentries.IsEmpty());
  auto* Ground = World->SpawnActor<AActor>();
  auto* Floor = NewObject<UStaticMeshComponent>(Ground);
  Ground->SetRootComponent(Floor);
  Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
  Floor->SetCollisionProfileName(TEXT("BlockAll"));
  Floor->SetWorldTransform(FTransform(FQuat::Identity,FVector(500,0,-50),FVector(15,9,1)));
  Floor->RegisterComponent();
  // Exercise the actual default map branch before explicitly driving wave states.
  auto* Practice = World->SpawnActor<AIsdkSamplePawnClass>();
  auto* Camera = NewObject<UCameraComponent>(Practice);
  Practice->SetRootComponent(Camera);
  Camera->SetWorldLocation(FVector(0,0,165));
  Camera->RegisterComponent();
  Practice->PopulateArena(Camera,TEXT("FMATunnel"));
  TestTrue(TEXT("Continuous combat by default"),Practice->WavePhase==Phase::Off && Practice->Sentries.Num()==3);
  if (Practice->Sentries.Num()==3)
  {
    TestTrue(TEXT("Opening volley"),FMath::IsNearlyEqual(Practice->Sentries[2]->UntilShot,3.44f));
    Practice->Sentries.Pop()->Destroy();
    Practice->PopulateArena(Camera,TEXT("FMATunnel"));
    TestTrue(TEXT("Replacement without round transition"),Practice->Sentries.Num()==3 && !Practice->HasResult());
    UGameplayStatics::ApplyDamage(Practice,100.f,nullptr,nullptr,nullptr);
    TestEqual(TEXT("Training KO"),Practice->Health,0.f);
    Practice->UpdateTraining(Camera,3.1f);
    TestTrue(TEXT("Automatic recovery"),Practice->Health==100.f && Practice->WavePhase==Phase::Off);
  }
  for (auto& Enemy : Practice->Sentries) Enemy->Destroy();
  Practice->Destroy();
  Step(.6f);
  float PreviousWindup = 10.f;
  for (int32 Round=0; Round<3; ++Round)
  {
    auto& Team = Player->Sentries;
    if (!TestTrue(TEXT("Three live shooters"),Player->WavePhase==Phase::Fighting &&
        Player->WaveIndex==Round && Team.Num()==3)) break;
    TestTrue(TEXT("Increasing tempo"),Team[0]->UntilShot<PreviousWindup &&
        Team[0]->UntilShot<Team[1]->UntilShot && Team[1]->UntilShot<Team[2]->UntilShot);
    PreviousWindup = Team[0]->UntilShot;
    Damage(20.f);
    Team[0]->RegisterSnap(true);
    Player->OnCounterHit();
    TestTrue(TEXT("Counter leaves a runner"),Team[1]->IsRushing() || Team[2]->IsRushing());
    Team[0]->Destroy();
    Step(5.f);
    TestTrue(TEXT("No replacement"),Player->WavePhase==Phase::Fighting && Team.Num()==3 && !IsValid(Team[0].Get()));
    FActorSpawnParameters Params;
    Params.Owner = Team[2];
    auto* Shot = World->SpawnActor<ASnapFireball>(Params);
    Shot->SetHostile();
    Team[1]->RegisterSnap(true);
    Team[2]->RegisterSnap(true);
    TestEqual(TEXT("Last kill protects from late hits"),Damage(100.f),0.f);
    Step(.01f);
    TestFalse(TEXT("Hostile projectile cleared"),IsValid(Shot));
    if (Round<2)
    {
      Step(3.9f);
      TestTrue(TEXT("Four second break"),Player->WavePhase==Phase::Break);
      Step(.2f);
    }
  }
  TestTrue(TEXT("Victory, health carries over"),Player->WavePhase==Phase::Won && Player->Health==40.f);
  Step(8.f);
  TestTrue(TEXT("Victory persists"),Player->WavePhase==Phase::Won);
  AIsdkSamplePawnClass::FCastHand Hands[2];
  Hands[0].Tracked = Hands[1].Tracked = true;
  auto Hold = [&](int32 Frames){ for (int32 I=0; I<Frames; ++I) Player->UpdateRestart(Hands,.05f); };
  Hold(30);
  TestTrue(TEXT("No accidental restart"),Player->HasResult());
  auto Restart = [&]()
  {
    Hands[1].Palm.Y = 32.;
    Hold(1);
    Hands[1].Palm.Y = 4.;
    Hold(16);
    Hands[1].Tracked = false;
    Hold(1);
    Hands[1].Tracked = true;
    Hold(12);
    TestTrue(TEXT("Tracking gap resets hold"),Player->HasResult());
    Hold(14);
    TestTrue(TEXT("Fresh start"),Player->WavePhase==Phase::Ready && Player->WaveIndex==0 &&
        Player->Sentries.IsEmpty() && Player->Health==100.f);
    Step(2.1f);
    TestTrue(TEXT("Wave one playable again"),Player->WavePhase==Phase::Fighting && Player->Sentries.Num()==3);
  };
  Restart();
  Damage(100.f);
  Step(.01f);
  Step(10.f);
  TestTrue(TEXT("Loss has no auto revive"),Player->WavePhase==Phase::Lost && Player->Health==0.f && !Player->HasLiveEnemy());
  Restart();
  for (const auto& Context : GEngine->GetWorldContexts())
  {
    if (Context.WorldType!=EWorldType::Editor || !Context.World() ||
        !Context.World()->GetName().Contains(TEXT("FMATunnel"))) continue;
    Player->RestartWaves();
    Ground->Destroy();
    for (TActorIterator<AStaticMeshActor> It(Context.World()); It; ++It)
    {
      auto* Original = It->GetStaticMeshComponent();
      if (!Original->GetStaticMesh() || !Original->IsQueryCollisionEnabled() ||
          Original->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Block) continue;
      auto* Part = World->SpawnActor<AActor>();
      auto* Mesh = NewObject<UStaticMeshComponent>(Part);
      Part->SetRootComponent(Mesh);
      Mesh->SetStaticMesh(Original->GetStaticMesh());
      Mesh->SetCollisionProfileName(TEXT("BlockAll"));
      Mesh->SetWorldTransform(Original->GetComponentTransform());
      Mesh->RegisterComponent();
    }
    FVector Eye(400,-340,165);
    FRotator Look = FRotator::ZeroRotator;
    for (TActorIterator<APlayerStart> It(Context.World()); It; ++It)
    {
      Eye = It->GetActorLocation()+FVector(0,0,70);
      Look.Yaw = It->GetActorRotation().Yaw;
      break;
    }
    AddInfo(FString::Printf(TEXT("FMATunnel formation eye %s yaw %.0f"),*Eye.ToString(),Look.Yaw));
    View->SetWorldLocationAndRotation(Eye,Look);
    Step(2.1f);
    TestTrue(TEXT("FMATunnel firing lanes"),Player->Sentries.Num()==3);
    for (double Side : {-1.,1.})
    {
      Player->RestartWaves();
      const FVector Center(Eye.X,Eye.Y,160.);
      const FVector Across = FRotationMatrix(Look).GetUnitAxis(EAxis::Y)*Side;
      FHitResult Hit;
      FCollisionQueryParams Query(SCENE_QUERY_STAT(WaveWallTest),false,Player);
      if (!TestTrue(TEXT("Tunnel wall found"),World->LineTraceSingleByChannel(Hit,Center,
          Center+Across*650.,ECC_Visibility,Query))) continue;
      const FVector NearWall = Hit.ImpactPoint-Across*55.;
      View->SetWorldLocationAndRotation(NearWall,Look);
      Step(2.1f);
      AddInfo(FString::Printf(TEXT("FMATunnel formation at %s"),*NearWall.ToString()));
      TestTrue(TEXT("Three firing lanes beside wall"),Player->Sentries.Num()==3);
    }
    break;
  }
  GEngine->DestroyWorldContext(World);
  World->DestroyWorld(false);
  return true;
}
#endif
