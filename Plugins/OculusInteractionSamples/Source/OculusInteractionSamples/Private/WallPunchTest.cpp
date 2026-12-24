#if WITH_DEV_AUTOMATION_TESTS
#include "AlchemyBreak.h"
#include "AlchemyWall.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FireSentry.h"
#include "IsdkSamplePawnClass.h"
#include "Misc/AutomationTest.h"
#include "PillarBurst.h"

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
#endif
