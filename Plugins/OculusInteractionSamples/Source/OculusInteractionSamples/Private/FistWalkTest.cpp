#if WITH_DEV_AUTOMATION_TESTS
#include "FistWalk.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGrabPullTest, "Alchemy.Move.GrabPull",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGrabPullTest::RunTest(const FString&)
{
  for (int32 Mask=0; Mask<=3; ++Mask)
  {
    for (int32 I=0; I<2; ++I)
    {
      FGrabPull Grip;
      const bool Enabled=AllowsFistMovement(Mask,I);
      FVector Wrist(35,0,-25);
      auto Frame=[&](float Curl){ return Grip.Update(.02f,Enabled,Curl,Wrist,Wrist); };
      for (int32 N=0; N<4; ++N) Frame(1.f);
      Frame(.5f);
      Wrist.X+=6.;
      const FVector Strike=Frame(.5f);
      Wrist.X-=6.;
      const FVector Return=Frame(.5f);
      const bool Walk=Mask==3 || (I==0 ? Mask==1 : Mask==2);
      TestTrue(TEXT("Only the selected movement hand can pull on a punch or recoil"),
          Grip.IsGripping()==Walk && (Walk ? Strike.X<0. : Strike.IsZero() && Return.IsZero()));
      Grip.Update(.02f,false,.5f,Wrist,Wrist);
      TestFalse(TEXT("Turning off movement clears held grip"),Grip.IsGripping());
    }
  }
  for (float Rate : {36.f,72.f,120.f})
  {
    const float Dt = 1.f/Rate;
    for (FVector Axis : {FVector::ForwardVector,-FVector::ForwardVector,FVector::RightVector,
                         -FVector::RightVector,FVector(.6,.8,0)})
    {
      FGrabPull Hand;
      FVector Wrist(48,-14,-30);
      auto Sample = [&](float Curl, bool bTracked = true)
      {
        return Hand.Update(Dt,bTracked,Curl,Wrist,Wrist);
      };
      Sample(.5f);
      TestFalse(TEXT("No grip on startup"),Hand.IsGripping());
      for (int32 I=0; I<Rate*.1f; ++I) Sample(1.1f);
      Sample(.5f);
      TestTrue(TEXT("Closed after open grips"),Hand.IsGripping());
      Wrist.Z -= 10.;
      TestTrue(TEXT("Vertical motion ignored"),Sample(.5f).IsZero());
      const int32 Frames = FMath::RoundToInt(Rate*.5f);
      FVector Total = FVector::ZeroVector;
      for (int32 I=0; I<Frames; ++I)
      {
        Wrist -= Axis*(25./Frames);
        const FVector Step = Sample(.5f);
        TestTrue(TEXT("Speed cap"),Step.Size() <= FGrabPull::MaxSpeed*Dt+.001);
        TestTrue(TEXT("Two grips cannot double speed"),FGrabPull::Combine(Step,Step).Equals(Step));
        Total += Step;
      }
      TestTrue(TEXT("25 cm pull travels 154 cm"),Total.Equals(Axis*154.,.01));
      TestTrue(TEXT("Holding still stops"),Sample(.5f).IsNearlyZero());
      TestTrue(TEXT("Open releases"),Sample(1.1f).IsZero() && !Hand.IsGripping());
      for (int32 I=0; I<Rate*.1f; ++I) Sample(1.1f);
      Sample(.5f);
      Wrist.X += 1.;
      TestTrue(TEXT("Tremor ignored"),Sample(.5f).IsZero());
      TestTrue(TEXT("Loss cancels grip"),Sample(.5f,false).IsZero() && !Hand.IsGripping());
      Wrist.X += 30.;
      TestTrue(TEXT("Reacquiring a fist never jumps"),Sample(.5f).IsZero() && !Hand.IsGripping());
    }
  }
  return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFistWalkTest, "Alchemy.Move.FistWalk",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFistWalkTest::RunTest(const FString&)
{
  constexpr float Open = 1.1f, Half = .77f, Fist = .5f, Up = .8f, Tucked = .35f;
  for (const bool bRight : {false, true})
  {
    // Left-hand positions, mirrored for the right hand.
    const auto At = [bRight](double X, double Y, double Z) { return FVector(X, bRight ? -Y : Y, Z); };
    const float Out = bRight ? 90.f : -90.f;
    const FVector Front = At(45, -10, -30), Rest = At(20, -18, -35), Hanging = At(0, -25, -75);
    for (const float Rate : {36.f, 72.f, 120.f})
    {
      const auto Hold = [Rate, bRight](FFistWalk& Walk, float Seconds, float Curl, float Thumb, const FVector& Reach,
                                       float Yaw = 0.f, bool bTracked = true)
      {
        for (float Time = 0.f; Time < Seconds; Time += 1.f / Rate)
        {
          Walk.Update(1.f / Rate, bTracked, Curl, Thumb, Reach, Yaw, bRight);
        }
      };
      for (const float Yaw : {0.f, 130.f})
      {
        const TPair<FVector, float> Sides[] = {{Front, 0.f}, {At(55, 0, -20), 0.f}, {At(25, -52, -30), Out}, {At(32, 12, -30), -Out}};
        for (const auto& Side : Sides)
        {
          const FVector Way = FRotator(0, Yaw + Side.Value, 0).Vector();
          FFistWalk Walk;
          Hold(Walk, .3f, Open, Up, Side.Key, Yaw);
          TestFalse(TEXT("Open hand does not walk"), Walk.IsWalking());
          Hold(Walk, .1f, Fist, Up, Side.Key, Yaw);  // The thumb folds last.
          Hold(Walk, .6f, Fist, Tucked, Side.Key, Yaw);
          TestTrue(TEXT("Closing walks toward the hand"), Walk.GetDirection().Equals(Way, .001));
          TestEqual(TEXT("Reaches full speed"), Walk.GetSpeed(), FFistWalk::MaxSpeed);
          // Moving the fist, looking away, loosening it or lifting the thumb must not steer.
          Hold(Walk, .5f, Half, Up, Rest, Yaw + 70.f);
          TestTrue(TEXT("Direction stays locked"), Walk.IsWalking() && Walk.GetDirection().Equals(Way, .001));
          Hold(Walk, .05f, Open, Up, Side.Key, Yaw);
          TestTrue(TEXT("Opening stops"), !Walk.IsWalking() && Walk.GetSpeed() == 0.f);
        }
        // Thumb up walks backward wherever the hand is.
        for (const FVector& Place : {Front, Rest})
        {
          const FVector Back = FRotator(0, Yaw + 180, 0).Vector();
          FFistWalk Thumb;
          Hold(Thumb, .3f, Open, Up, Place, Yaw);
          Hold(Thumb, .7f, .75f, Up, Place, Yaw);
          TestTrue(TEXT("Thumb up walks backward"), Thumb.IsWalking() && Thumb.GetDirection().Equals(Back, .001));
          Hold(Thumb, .3f, .9f, .5f, Place, Yaw);
          TestTrue(TEXT("Loose thumb pose keeps walking"), Thumb.IsWalking());
          FFistWalk Fold = Thumb;
          Hold(Thumb, .05f, Open, Up, Place, Yaw);
          TestFalse(TEXT("Opening stops backward"), Thumb.IsWalking());
          Hold(Fold, .3f, Fist, Tucked, Place, Yaw);
          TestFalse(TEXT("Folding the thumb stops"), Fold.IsWalking());
        }
      }
      FFistWalk Neutral, Closed, Slow, Low, Gap;
      Hold(Neutral, .3f, Open, Up, Rest);
      Hold(Neutral, .4f, Fist, Tucked, Rest);
      Hold(Neutral, .4f, Fist, Tucked, Front);
      TestFalse(TEXT("A fist closed at rest cannot be dragged into a walk"), Neutral.IsWalking());
      Hold(Closed, 1.f, Fist, Up, Front);
      TestFalse(TEXT("A hand that never opened does not walk"), Closed.IsWalking());
      Hold(Slow, .3f, Open, Up, Front);
      Hold(Slow, 1.2f, .82f, Tucked, Front);
      Hold(Slow, .3f, Fist, Tucked, Front);
      TestFalse(TEXT("Closing long after opening does not walk"), Slow.IsWalking());
      Hold(Low, .3f, Open, 0.f, Hanging);
      Hold(Low, .3f, Fist, 0.f, Hanging);
      TestFalse(TEXT("A hanging arm does not walk"), Low.IsWalking());
      Hold(Gap, .3f, Open, Up, Front);
      Hold(Gap, .5f, Fist, Tucked, Front);
      Hold(Gap, .2f, 2.f, 0.f, FVector::ZeroVector, 0.f, false);
      TestTrue(TEXT("Short tracking gap keeps walking"), Gap.IsWalking());
      Hold(Gap, .2f, 2.f, 0.f, FVector::ZeroVector, 0.f, false);
      TestFalse(TEXT("Lost hand stops"), Gap.IsWalking());
    }
  }
  return true;
}
#endif
