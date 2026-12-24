#include "AlchemyBreak.h"

#include "AlchemyWall.h"
#include "FireSentry.h"
#include "PillarBurst.h"
#include "IsdkSamplePawnClass.h"
#include "WallSpike.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Components/SkinnedMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float FlashTime = .4f;
constexpr float MarkTime = 5.f;
}

AAlchemyBreak::AAlchemyBreak()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Surface")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Arc(TEXT("/Game/Gloves/M_WallArc.M_WallArc"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(
      TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Stone(TEXT("/Game/Gloves/S_WallRise.S_WallRise"));
  static ConstructorHelpers::FObjectFinder<USoundAttenuation> Near(TEXT("/Game/Gloves/ATT_WallRise.ATT_WallRise"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rock(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Dense(TEXT("/Game/FMATunnel/SM_FT_WallDent.SM_FT_WallDent"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Relief(TEXT("/Game/FMATunnel/M_FT_WallDent.M_FT_WallDent"));
  DentMesh = Dense.Object;
  DentMaterial = Relief.Object;
  StoneMaterial = Rock.Object;
  CrackMesh = Cube.Object;
  CrackBase = Plain.Object;
  Sound = Stone.Object;
  Attenuation = Near.Object;
  Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
  Flash->SetupAttachment(GetRootComponent());
  Flash->SetStaticMesh(Plane.Object);
  Flash->SetMaterial(0, Arc.Object);
  Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Flash->SetCastShadow(false);
  Flash->SetRelativeLocation(FVector(0, 0, 1.2));
  Flash->SetRelativeScale3D(FVector(.9));
  Cracks = CreateDefaultSubobject<USceneComponent>(TEXT("Cracks"));
  Cracks->SetupAttachment(GetRootComponent());
}

AAlchemyBreak* AAlchemyBreak::Break(AActor& Caster, const FHitResult& Hit, FVector Punch)
{
  auto* Wall = Cast<AAlchemyWall>(Hit.GetActor());
  if (Wall && Wall->PendingPunch.IsValid()) return nullptr;
  FActorSpawnParameters Params;
  Params.Owner = &Caster;
  auto* Effect = Caster.GetWorld()->SpawnActor<AAlchemyBreak>(Hit.ImpactPoint,
      FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator(), Params);
  // Push the rubble away from the hand instead of into the player's face.
  FHitResult Away = Hit;
  Away.ImpactNormal = -Hit.ImpactNormal;
  auto* Spike = Cast<AWallSpike>(Hit.GetActor());
  const bool Directed = Effect && Wall && !Wall->IsPlatform() && !Punch.IsNearlyZero();
  const bool Counter = Directed || (Effect && Wall && Wall->CanCounter(&Caster));
  if (Directed)
  {
    // Hold only this slab. Hand tracking, the HMD and the rest of the world keep ticking.
    Effect->bPunched = true;
    Effect->Strength = FMath::SmoothStep(85.f,320.f,float(Punch.Size()));
    Effect->HitStop = FMath::Lerp(.045f,.085f,Effect->Strength);
    Effect->HeldWall = Wall;
    Effect->HeldLaunch = Punch.GetSafeNormal()*(1400.+800.*Effect->Strength);
    Wall->PendingPunch = Effect;
  }
  else if (Wall)
  {
    FVector Launch = FVector::ZeroVector;
    if (Counter)
    {
      Launch = (Wall->CounterTarget()-Hit.ImpactPoint).GetSafeNormal()*1600.;
      Effect->FireStones(Hit.ImpactPoint,Launch);
    }
    Wall->Shatter(Away,Launch);
  }
  else if (Spike)
  {
    Spike->Shatter(Away);
  }
  if (Effect)
  {
    const bool bScenery = !Wall && !Spike;
    Effect->FlashFX = Effect->Flash->CreateDynamicMaterialInstance(0);
    if (Directed && Effect->FlashFX)
      Effect->FlashFX->SetScalarParameterValue(TEXT("Progress"),.34f);
    if (bScenery)
    {
      Effect->MarkSurface(Hit);
    }
    Effect->SetLifeSpan(bScenery ? MarkTime : (Counter ? 1.f : FlashTime));
    if (Effect->Sound)
    {
      UGameplayStatics::PlaySoundAtLocation(Effect, Effect->Sound, Hit.ImpactPoint, FRotator::ZeroRotator,
          Directed ? .55f : (bScenery ? .7f : 1.f), Directed ? .78f : (bScenery ? 1.5f : 1.25f),
          0.f, Effect->Attenuation);
    }
  }
  return Effect;
}

void AAlchemyBreak::RestoreWall()
{
  for (auto& Original : Originals)
    if (Original.IsValid()) Original->SetVisibility(true);
  Originals.Reset();
  for (auto& Skin : Skins)
    if (IsValid(Skin.Get())) Skin->DestroyComponent();
  Skins.Reset();
  DentFX = nullptr;
}

void AAlchemyBreak::EndPlay(const EEndPlayReason::Type Reason)
{
  RestoreWall();
  Super::EndPlay(Reason);
}

void AAlchemyBreak::InstallDent(const FHitResult& Hit, USkinnedMeshComponent& Pose)
{
  auto* Source = Cast<UStaticMeshComponent>(Hit.GetComponent());
  if (!DentMesh || !DentMaterial || !Source || !Source->GetStaticMesh() ||
      Source->GetStaticMesh()->GetFName()!=TEXT("SM_FT_Wall")) return;
  const FVector N = Hit.ImpactNormal;
  const FVector Hip = Pose.GetBoneLocation(TEXT("pelvis"));
  const FVector Chest = Pose.GetBoneLocation(TEXT("spine_03"));
  const FVector Center = FVector::PointPlaneProject((Chest+Hip)*.5,Hit.ImpactPoint,N);
  DentFX = UMaterialInstanceDynamic::Create(DentMaterial,this);
  DentFX->SetVectorParameterValue(TEXT("DentCenter"),FLinearColor(Center));
  DentFX->SetVectorParameterValue(TEXT("DentOutward"),FLinearColor(N));
  struct FJoint { const TCHAR* Param; const TCHAR* Bone; };
  for (auto Joint : {
      FJoint{TEXT("DentHip"),TEXT("pelvis")}, FJoint{TEXT("DentChest"),TEXT("spine_03")},
      FJoint{TEXT("DentHeadPos"),TEXT("head")}, FJoint{TEXT("DentElbowL"),TEXT("lowerarm_l")},
      FJoint{TEXT("DentElbowR"),TEXT("lowerarm_r")}, FJoint{TEXT("DentFistL"),TEXT("hand_l")},
      FJoint{TEXT("DentFistR"),TEXT("hand_r")}, FJoint{TEXT("DentKneeL"),TEXT("calf_l")},
      FJoint{TEXT("DentKneeR"),TEXT("calf_r")}, FJoint{TEXT("DentFootL"),TEXT("foot_l")},
      FJoint{TEXT("DentFootR"),TEXT("foot_r")}})
  {
    const FVector Offset = FVector::VectorPlaneProject(Pose.GetBoneLocation(Joint.Bone)-Center,N);
    DentFX->SetVectorParameterValue(Joint.Param,FLinearColor(Offset));
  }
  TArray<UStaticMeshComponent*> Sections{Source};
  // Match both halves of an imprint that crosses a modular seam.
  for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
  {
    auto* Part = It->GetStaticMeshComponent();
    if (Part && Part!=Source && Part->GetStaticMesh()==Source->GetStaticMesh() &&
        Part->Bounds.GetBox().ComputeSquaredDistanceToPoint(Center)<FMath::Square(156.))
      Sections.Add(Part);
  }
  for (TActorIterator<AAlchemyBreak> It(GetWorld()); It; ++It)
  {
    if (*It==this) continue;
    for (auto* Part : Sections)
      if (It->Originals.Contains(Part)) { It->RestoreWall(); break; }
  }
  for (auto* Part : Sections)
  {
    if (!Part->IsVisible()) continue;
    auto* Skin = NewObject<UStaticMeshComponent>(this);
    Skin->SetStaticMesh(DentMesh);
    Skin->SetMaterial(0,DentFX);
    Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skin->SetGenerateOverlapEvents(false);
    Skin->SetCanEverAffectNavigation(false);
    Skin->SetWorldTransform(Part->GetComponentTransform());
    Skin->SetBoundsScale(1.15f);
    Skin->RegisterComponent();
    Part->SetVisibility(false);
    Originals.Add(Part);
    Skins.Add(Skin);
  }
  if (Skins.IsEmpty()) DentFX = nullptr;
}

bool AAlchemyBreak::WallSlam(AActor& Victim, const FHitResult& Hit, float Force, USkinnedMeshComponent& Pose)
{
  UWorld& World = *Victim.GetWorld();
  const FVector Normal = Hit.ImpactNormal;
  const FRotator Facing = FRotationMatrix::MakeFromZ(Normal).Rotator();
  auto* Scar = World.SpawnActor<AAlchemyBreak>(Hit.ImpactPoint+Normal*.7,Facing);
  if (!Scar) return false;
  Scar->Strength = Force;
  Scar->InstallDent(Hit,Pose);
  Scar->bWallSlam = true;
  Scar->SetLifeSpan(MarkTime);
  Scar->Flash->SetVisibility(false);
  Scar->Cracks->SetRelativeScale3D(FVector(.15));
  // Build one instanced fan of tapering fissures in the contact plane.
  auto* Lines = NewObject<UInstancedStaticMeshComponent>(Scar);
  Lines->SetupAttachment(Scar->Cracks);
  Lines->SetStaticMesh(Scar->CrackMesh);
  Lines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Lines->SetCastShadow(false);
  auto* Dark = UMaterialInstanceDynamic::Create(Scar->CrackBase,Scar);
  Dark->SetVectorParameterValue(TEXT("Color"),FLinearColor(.003f,.002f,.002f));
  Lines->SetMaterial(0,Dark);
  auto Segment = [Lines](FVector From, double Angle, double Length, double Width)
  {
    const FRotator Turn(0,Angle,0);
    const FVector To = From+Turn.Vector()*Length;
    Lines->AddInstance(FTransform(Turn,(From+To)*.5,FVector((Length+Width)*.01,Width*.01,.006)));
    return To;
  };
  for (int32 Ray=0; Ray<11; ++Ray)
  {
    double Angle = Ray*360./11.+FMath::FRandRange(-9.,9.);
    FVector From = Scar->DentFX ? FRotator(0,Angle,0).Vector()*38. : FVector::ZeroVector;
    const double Radius = (70.+Force*50.)*FMath::FRandRange(.68,1.1);
    for (int32 I=0; I<4; ++I)
    {
      From = Segment(From,Angle,Radius*(.34-I*.06),4.2-I*1.14);
      if (I==1) Segment(From,Angle+(Ray%2 ? 48. : -48.),Radius*.24,1.35);
      Angle += FMath::FRandRange(-34.,34.);
    }
  }
  Lines->RegisterComponent();
  if (auto* Dust = World.SpawnActor<APillarBurst>(Hit.ImpactPoint,Facing))
    Dust->WallSlam(Force);
  if (auto* Debris = AAlchemyWall::CreateDebris(World,Hit.ImpactPoint))
  {
    for (int32 I=0; I<14; ++I)
    {
      const FVector Edge = FRotator(0,I*360./14.,0).Vector()*FMath::FRandRange(16.,46.);
      const FVector Position = Scar->GetActorTransform().TransformPosition(Edge+FVector(0,0,15));
      const double Size = FMath::FRandRange(.045,.11)*(1.+.25*Force);
      AAlchemyWall::ThrowFragment(*Debris,Hit,FMath::VRand().ToOrientationQuat(),Position,
          FVector(Size,Size*.48,Size*1.35),false);
    }
    auto* Brick = UMaterialInstanceDynamic::Create(Scar->CrackBase,Debris);
    Brick->SetVectorParameterValue(TEXT("Color"),FLinearColor(.22f,.105f,.045f));
    TInlineComponentArray<UStaticMeshComponent*> Fragments(Debris);
    for (auto* Chip : Fragments)
    {
      Chip->SetMaterial(0,Brick);
      Chip->SetPhysicsLinearVelocity(Chip->GetPhysicsLinearVelocity().GetClampedToMaxSize(340.));
    }
  }
  return Scar->DentFX!=nullptr;
}

void AAlchemyBreak::MarkSurface(const FHitResult& Hit)
{
  auto* Dark = UMaterialInstanceDynamic::Create(CrackBase, this);
  Dark->SetVectorParameterValue(TEXT("Color"), FLinearColor(.004f, .004f, .005f));
  constexpr int32 Rays = 7;
  for (int32 Ray = 0; Ray < Rays; ++Ray)
  {
    // Each crack is three shrinking pieces that bend a little.
    double Angle = 360. / Rays * Ray + FMath::FRandRange(-16., 16.);
    FVector From = FVector::ZeroVector;
    for (int32 Piece = 0; Piece < 3; ++Piece)
    {
      const double Length = FMath::FRandRange(7., 12.) * (1. - Piece * .22);
      const FVector To = From + FRotator(0, Angle, 0).Vector() * Length;
      auto* Crack = NewObject<UStaticMeshComponent>(this);
      Crack->SetupAttachment(Cracks);
      Crack->SetStaticMesh(CrackMesh);
      Crack->SetMaterial(0, Dark);
      Crack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
      Crack->SetCastShadow(false);
      Crack->SetRelativeLocationAndRotation((From + To) * .5, FRotator(0, Angle, 0));
      Crack->SetRelativeScale3D(FVector((Length + .5) * .01, .013 - Piece * .004, .008));
      Crack->RegisterComponent();
      From = To;
      Angle += FMath::FRandRange(-38., 38.);
    }
  }
  if (AActor* Debris = AAlchemyWall::CreateDebris(*GetWorld(), Hit.ImpactPoint))
  {
    for (int32 Index = 0; Index < 9; ++Index)
    {
      const FVector Offset(FMath::FRandRange(-13., 13.), FMath::FRandRange(-13., 13.), 7.);
      AAlchemyWall::ThrowFragment(*Debris, Hit, FMath::VRand().ToOrientationQuat(),
          GetActorTransform().TransformPosition(Offset), FVector(.09), false);
    }
  }
}

void AAlchemyBreak::Impact(FVector Point, FVector Direction, bool bEnemy)
{
  if (auto* Burst = GetWorld()->SpawnActor<APillarBurst>(Point,Direction.Rotation()))
    Burst->Impact(Point,Direction,Strength,bEnemy);
}

void AAlchemyBreak::FireStones(FVector Origin, FVector Launch)
{
  const FRotationMatrix Frame(Launch.Rotation());
  const int32 Radius = bPunched ? 3 : 2;
  for (int32 I=-Radius; I<=Radius; ++I)
  {
    auto* Rock = NewObject<UStaticMeshComponent>(this);
    Rock->SetupAttachment(GetRootComponent());
    Rock->SetStaticMesh(CrackMesh);
    Rock->SetMaterial(0,StoneMaterial);
    Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rock->RegisterComponent();
    const FVector Offset = Frame.GetUnitAxis(EAxis::Y)*I*9. + Frame.GetUnitAxis(EAxis::Z)*(I%2)*8.;
    const double Size = I==0 && bPunched ? 1.35+.45*Strength : 1.;
    Rock->SetWorldTransform(FTransform(Frame.Rotator(),Origin+Offset,FVector(.25,.13,.14)*Size));
    Stones.Add(Rock);
    const FVector Axis = (Launch.GetSafeNormal()+Offset*(bPunched ? .005 : .001)).GetSafeNormal();
    Velocities.Add(Axis*Launch.Size()*(1.-.035*FMath::Abs(I)));
  }
}

void AAlchemyBreak::AdvanceStones(float Dt)
{
  FCollisionQueryParams Query(SCENE_QUERY_STAT(CounterStone),false,GetOwner());
  for (int32 I=Stones.Num()-1; I>=0; --I)
  {
    auto* Rock = Stones[I].Get();
    const FVector Start = Rock->GetComponentLocation();
    const FVector End = Start+Velocities[I]*Dt;
    FHitResult Hit;
    if (!GetWorld()->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_Visibility,
          FCollisionShape::MakeSphere(6.f),Query))
    {
      Rock->SetWorldLocation(End);
      Rock->AddLocalRotation(FRotator(460.*Dt,0,230.*Dt));
      continue;
    }
    if (auto* Enemy = Cast<AFireSentry>(Hit.GetActor()); Enemy && !Enemy->IsDefeated())
    {
      Impact(Hit.ImpactPoint,Velocities[I].GetSafeNormal(),true);
      Enemy->KnockAway(Velocities[I],AFireSentry::ELaunch::Punch);
      if (auto* Player = Cast<AIsdkSamplePawnClass>(GetOwner())) Player->OnCounterHit();
      for (auto& Part : Stones) Part->DestroyComponent();
      Stones.Reset();
      Velocities.Reset();
      return;
    }
    Rock->DestroyComponent();
    Stones.RemoveAtSwap(I);
    Velocities.RemoveAtSwap(I);
  }
}

void AAlchemyBreak::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  if (HitStop>0.f)
  {
    auto* Wall = HeldWall.Get();
    if (!Wall)
    {
      Destroy();
      return;
    }
    // Preserve the fraction of the frame after release, never the held travel time.
    const float Held = FMath::Min(HitStop,DeltaSeconds);
    HitStop -= Held;
    if (HitStop>0.f) return;
    DeltaSeconds -= Held;
    FHitResult Fracture;
    Fracture.ImpactPoint = GetActorLocation();
    Fracture.ImpactNormal = HeldLaunch.GetSafeNormal();
    Wall->PendingPunch.Reset();
    Wall->Shatter(Fracture,HeldLaunch);
    HeldWall.Reset();
    Impact(Fracture.ImpactPoint,Fracture.ImpactNormal,false);
    FireStones(Fracture.ImpactPoint,HeldLaunch);
  }
  Age += DeltaSeconds;
  if (DeltaSeconds>0.f && !Stones.IsEmpty()) AdvanceStones(DeltaSeconds);
  if (FlashFX)
  {
    FlashFX->SetScalarParameterValue(TEXT("Progress"), .34f + .66f * FMath::SmoothStep(0.f, FlashTime, Age));
  }
  if (Age >= FlashTime)
  {
    Flash->SetVisibility(false);
  }
  const float Fade = FMath::Clamp((MarkTime - Age) / .7f, .01f, 1.f);
  if (DentFX && (Age<.14f || Age-DeltaSeconds<.1f || Fade<1.f))
  {
    const float Depth = (22.f+10.f*Strength)*FMath::SmoothStep(0.f,.085f,Age)*Fade;
    DentFX->SetScalarParameterValue(TEXT("DentDepth"),Depth);
  }
  if (bWallSlam && Age<.14f)
  {
    Cracks->SetRelativeScale3D(FVector(.15+.85*FMath::SmoothStep(0.f,.10f,Age)));
  }
  else if (Fade < 1.f)
  {
    Cracks->SetRelativeScale3D(FVector(Fade));
  }
}
