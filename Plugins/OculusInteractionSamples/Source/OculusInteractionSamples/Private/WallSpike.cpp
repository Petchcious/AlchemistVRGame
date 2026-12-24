#include "WallSpike.h"
#include "StonePrison.h"
#include "PillarBurst.h"
#include "SnapFireball.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AWallSpike::AWallSpike()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Touch")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
  Thorn=Cone.Object;
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Arc(TEXT("/Game/Gloves/M_WallArc.M_WallArc"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Thread(TEXT("/Game/Gloves/M_FlashFilament.M_FlashFilament"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/Gloves/S_WallRise.S_WallRise"));
  Rise = Sound.Object;
  auto Piece = [&](FName Name, UStaticMesh* Mesh, UMaterialInterface* Material)
  {
    auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
    Part->SetupAttachment(GetRootComponent());
    Part->SetStaticMesh(Mesh);
    Part->SetMaterial(0, Material);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetVisibility(false);
    return Part;
  };
  Crest = Piece(TEXT("Pulse"), Plane.Object, Arc.Object);
  Trail = Piece(TEXT("Current"), Plane.Object, Thread.Object);
  Crest->SetCastShadow(false);
  Trail->SetCastShadow(false);
  for (FName Name : {FName("MainPillar"), FName("RearPillar"), FName("FrontPillar")})
    Spikes.Add(Piece(Name, Block.Object, Stone.Object));
  for (FName Name : {FName("ArcLeft"), FName("ArcRight")})
  {
    auto* Bolt = Piece(Name, Plane.Object, Thread.Object);
    Bolt->SetCastShadow(false);
    Bolts.Add(Bolt);
  }
}

AWallSpike* AWallSpike::CastFrom(AActor& Caster, const FHitResult& Surface, FVector Eye, FVector Look, bool bPrison)
{
  const FVector N = Surface.ImpactNormal;
  const bool bGround = N.Z >= .8;
  if (bPrison && !bGround) return nullptr;
  if ((!bGround && FMath::Abs(N.Z) > .25) || !Surface.GetComponent() || Cast<AAlchemyWall>(Surface.GetActor())) return nullptr;
  const FVector ProbeAxis = bGround ? FVector::UpVector : N;
  UWorld* World = Caster.GetWorld();
  const FVector Origin = Surface.ImpactPoint;
  const FVector Along = FVector::VectorPlaneProject(Look.GetSafeNormal2D(),N).GetSafeNormal2D();
  FCollisionQueryParams Probe(SCENE_QUERY_STAT(WallPulse), false, &Caster);
  // The runner can overlap the side-wall probe. Only ignore capsules when planning the path.
  for (TActorIterator<AFireSentry> It(World); It; ++It)
    if (bGround || It->IsRushing()) Probe.AddIgnoredActor(*It);
  AFireSentry* TargetEnemy = nullptr;
  TArray<FVector> BestPath;
  FVector BestTip = FVector::ZeroVector;
  double Best = TNumericLimits<double>::Max();
  for (TActorIterator<AFireSentry> It(World); It; ++It)
  {
    if (It->IsDefeated() || It->IsAirborne() || It->IsImprisoned()) continue;
    const FVector Chest = It->GetActorLocation() - FVector::UpVector * 17.;
    const double Depth = FVector::DotProduct(Chest-Origin,ProbeAxis);
    FVector Run = Chest-Origin-ProbeAxis*Depth;
    if (bGround) Run.Z = Depth-118.;
    else if (Depth < (It->IsRushing() ? 40. : 55.) || Depth > 850.) continue;
    if (Run.Size2D() < 90. || Run.Size() > 1250.) continue;
    const double Score = (It->IsRushing() ? -2500. : 0.) + Run.Size() + Depth*.45 - 450.*FVector::DotProduct(Along,Run.GetSafeNormal2D());
    if (Score >= Best) continue;

    // Sample the actual surface across module seams and recessed alcoves.
    const int32 Steps = FMath::CeilToInt(Run.Size()/35.);
    TArray<FVector> Points{Origin};
    for (int32 I = 1; I <= Steps; ++I)
    {
      const FVector P = Origin + Run*(double(I)/Steps);
      FHitResult Wall;
      if (!World->LineTraceSingleByChannel(Wall,P+ProbeAxis*48.,P-ProbeAxis*145.,ECC_Visibility,Probe) ||
          FVector::DotProduct(Wall.ImpactNormal,N) < .75 || Cast<AAlchemyWall>(Wall.GetActor()) ||
          Cast<AFireSentry>(Wall.GetActor())) break;
      if (bGround && (Wall.ImpactNormal.Z < .8 || FMath::Abs(Wall.ImpactPoint.Z-Points.Last().Z) > 26. ||
          World->LineTraceTestByChannel(Points.Last()+ProbeAxis*12.,Wall.ImpactPoint+ProbeAxis*12.,ECC_Visibility,Probe))) break;
      Points.Add(Wall.ImpactPoint);
    }
    if (Points.Num() != Steps+1) continue;
    const FVector Base = Points.Last();
    if (bGround && FMath::Abs(Chest.Z-Base.Z-118.) > 24.) continue;
    const FVector Axis = (Chest-Base).GetSafeNormal();
    if (FVector::Dist2D(Eye,FMath::ClosestPointOnSegment(Eye,Base,Chest)) < 80.) continue;
    FHitResult Block;
    if (World->LineTraceSingleByChannel(Block,Base+Axis*5.,Chest,ECC_Visibility,Probe)
        && !Cast<AFireSentry>(Block.GetActor())) continue;
    TargetEnemy = *It;
    Best = Score;
    BestPath = MoveTemp(Points);
    BestTip = Chest;
  }
  if (BestPath.IsEmpty()) return nullptr;
  FActorSpawnParameters Params;
  Params.Owner = &Caster;
  auto* Wave = World->SpawnActor<AWallSpike>(Origin, FRotator::ZeroRotator, Params);
  if (!Wave) return nullptr;
  Wave->Normal = N;
  Wave->Path = MoveTemp(BestPath);
  Wave->Travel = FMath::Clamp(float(FVector::Distance(Origin,Wave->Path.Last())/1050.),.25f,1.2f);
  if (TargetEnemy && TargetEnemy->IsRushing()) TargetEnemy->BraceForWave(Wave->Travel+.2f);
  Wave->Strike = (BestTip-Wave->Path.Last()).GetSafeNormal();
  Wave->Reach = bGround ? 245.f : FVector::Distance(BestTip,Wave->Path.Last()) + 34.;
  // Measure along the surface, not across the corridor to the target.
  const double Distance = FVector::VectorPlaneProject(Wave->Path.Last()-Origin,ProbeAxis).Size2D();
  const int32 Count = FMath::Clamp(FMath::RoundToInt(Distance/205.),1,6);
  Wave->PillarPitch = FMath::Clamp(Distance/(3.*Count),28.,80.);
  // Keep the rear edge clear of the caster on short casts.
  Wave->PillarPitch = FMath::Min(Wave->PillarPitch,float((Distance-45.)/1.5));
  if (bPrison)
  {
    Wave->bCaptureWave=true;
    Wave->PrisonTarget=TargetEnemy;
  }
  else if (Count > 1)
  {
    // Only the leading wave draws a trail. Each site owns its collision and blast.
    AWallSpike* Following = Wave;
    for (int32 I=Count-1; I>0; --I)
    {
      const float Fraction = float(I)/Count;
      const float Index = Fraction*(Wave->Path.Num()-1);
      const int32 Lo = int32(Index);
      FVector Base = FMath::Lerp(Wave->Path[Lo],Wave->Path[Lo+1],Index-Lo);
      if (!bGround)
      {
        // Seat each group on the actual face even across a recessed module seam.
        FHitResult Face;
        const FVector PlanePoint = FVector::PointPlaneProject(Base,Origin,N);
        if (!World->LineTraceSingleByChannel(Face,PlanePoint+N*48.,PlanePoint-N*145.,ECC_Visibility,Probe) ||
            FVector::DotProduct(Face.ImpactNormal,N) < .75 || Cast<AAlchemyWall>(Face.GetActor()) ||
            Cast<AFireSentry>(Face.GetActor())) continue;
        Base = Face.ImpactPoint;
      }
      const FVector Axis = bGround ? FVector::UpVector : N;
      const float Length = bGround ? 115.f+100.f*Fraction :
          FMath::Lerp(125.f,FMath::Clamp(Wave->Reach,165.f,360.f),Fraction);
      if (FVector::Dist2D(Eye,FMath::ClosestPointOnSegment(Eye,Base,Base+Axis*Length)) < 130.) continue;
      auto* Site = World->SpawnActor<AWallSpike>(Base,FRotator::ZeroRotator,Params);
      if (!Site) continue;
      Site->Normal = N;
      Site->PillarPitch = Wave->PillarPitch;
      Site->bIntermediate = true;
      Site->Path = {Origin,Base};
      Site->Travel = Wave->Travel*Fraction;
      Site->Strike = Axis;
      // Leave the firing lane open for the rising target.
      Site->Reach = TargetEnemy && TargetEnemy->IsRushing() ? FMath::Min(Length,32.f) : Length;
      Site->NextInRow = Following;
      Following = Site;
    }
  }
  Wave->CrestFX = Wave->Crest->CreateDynamicMaterialInstance(0);
  if (auto* Thread = Wave->Trail->CreateDynamicMaterialInstance(0))
  {
    Thread->SetScalarParameterValue(TEXT("Born"),World->GetTimeSeconds());
    Thread->SetScalarParameterValue(TEXT("Ice"),1.f);
  }
  return Wave;
}

bool AWallSpike::CastForest(AActor& Caster, const FHitResult& Ground, FVector Eye, FVector Look)
{
  if (Ground.ImpactNormal.Z<.8) return false;
  UWorld* World=Caster.GetWorld();
  const FVector Start=Ground.ImpactPoint;
  const FVector Forward=Look.GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
  const FVector Side=FVector::CrossProduct(FVector::UpVector,Forward);
  FVector Center=Start+Forward*430.;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(ThornBed),false,&Caster);
  for (TActorIterator<AFireSentry> It(World); It; ++It) Query.AddIgnoredActor(*It);
  // Prefer the enemy under the gaze. An empty lane still lets the player lay a trap.
  double Best=.76;
  for (TActorIterator<AFireSentry> It(World); It; ++It)
  {
    if (It->IsDefeated() || It->IsAirborne() || It->IsImprisoned()) continue;
    const FVector Delta=It->GetActorLocation()-Eye;
    const double Score=FVector::DotProduct(Forward,Delta.GetSafeNormal2D())-.00006*Delta.Size2D();
    if (Score<=Best || Delta.Size2D()<175. || Delta.Size2D()>1000. ||
        World->LineTraceTestByChannel(Eye,It->GetActorLocation(),ECC_Visibility,Query)) continue;
    Center=It->GetActorLocation()-FVector::UpVector*135.;
    Best=Score;
  }
  FActorSpawnParameters Params;
  Params.Owner=&Caster;
  int32 Sites=0;
  for (int32 Row=-1; Row<=1; ++Row)
  for (int32 Col=-1; Col<=1; ++Col)
  {
    const FVector P=Center+Forward*(Row*128.+Col*16.)+Side*(Col*123.+Row*19.);
    if (FVector::Dist2D(P,Eye)<120.) continue;
    FHitResult Floor;
    if (!World->LineTraceSingleByChannel(Floor,P+FVector(0,0,65),P-FVector(0,0,85),ECC_Visibility,Query) ||
        Floor.ImpactNormal.Z<.85 || Cast<AAlchemyWall>(Floor.GetActor()) || Cast<AWallSpike>(Floor.GetActor()) ||
        Cast<AStonePrison>(Floor.GetActor())) continue;
    const FVector Base=Floor.ImpactPoint;
    const FVector Up(0,0,15);
    if (World->LineTraceTestByChannel(Start+Up,Base+Up,ECC_Visibility,Query) ||
        World->SweepTestByChannel(Base+FVector(0,0,45),Base+FVector(0,0,90),FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(41.f),Query)) continue;
    auto* Site=World->SpawnActor<AWallSpike>(Base,FRotator::ZeroRotator,Params);
    if (!Site) continue;
    Site->bForest=true;
    Site->bIntermediate=Row!=0 || Col!=0;
    Site->Normal=Site->Strike=FVector::UpVector;
    Site->Path={Start,Base};
    Site->Travel=.18f+.085f*(Row+1)+.032f*FMath::Abs(Col);
    Site->Reach=Row==0 && Col==0 ? 244.f : 150.f+14.f*(Row+1)+23.f*FMath::Abs(Col);
    Site->PillarPitch=86.f;
    Site->Spikes[0]->SetStaticMesh(Site->Thorn);
    ++Sites;
  }
  return Sites>0;
}

void AWallSpike::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  if (ChainDelay > 0.f)
  {
    ChainDelay -= DeltaSeconds;
    if (ChainDelay <= 0.f)
    {
      FHitResult Hit;
      Hit.ImpactPoint = ChainPoint;
      Hit.ImpactNormal = ChainNormal;
      ASnapFireball::PlayExplosion(*this, Hit);
      Shatter(Hit, true);
      return;
    }
  }
  if (Path.Num() < 2) return;
  Age += DeltaSeconds;
  auto Sample = [&](float T)
  {
    const float P = FMath::Clamp(T,0.f,1.f)*(Path.Num()-1);
    const int32 I = FMath::Min(int32(P),Path.Num()-2);
    return FMath::Lerp(Path[I],Path[I+1],P-I)+Normal*4.;
  };
  const FVector Head = Sample(Age/Travel);
  const FVector Tail = Sample((Age-.19f)/Travel);
  const float Phase = Age-Travel;
  if (bIntermediate && Phase <= 0.f) return;
  if (!CrestFX) CrestFX = Crest->CreateDynamicMaterialInstance(0);
  Crest->SetVisibility(Phase < .34f);
  Crest->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Normal).ToQuat(),Head,
      FVector(.78+FMath::SmoothStep(-.09f,.08f,Phase)*.88)));
  if (CrestFX) CrestFX->SetScalarParameterValue(TEXT("Progress"), .34f+.66f*FMath::SmoothStep(0.f,.34f,Phase));
  Trail->SetVisibility(!bIntermediate && (Head-Tail).Size() > 1.);
  if (Trail->IsVisible())
  {
    Trail->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Head-Tail,Normal).ToQuat(),
        (Head+Tail)*.5,FVector((Head-Tail).Size()*.01,.58,1.)));
  }
  if (Phase <= 0.f) return;
  const FVector Base = Path.Last();
  if (bCaptureWave)
  {
    if (!bStruck)
    {
      bStruck=true;
      if (IsValid(GetOwner()) && PrisonTarget.IsValid() &&
          AStonePrison::Capture(*GetOwner(),*PrisonTarget.Get(),Base) && Rise)
        UGameplayStatics::PlaySoundAtLocation(this,Rise,Base,.7f,.82f);
    }
    if (Phase>=.34f) Destroy();
    return;
  }
  const FQuat Frame = FRotationMatrix::MakeFromZX(Strike,Base-Path[0]).ToQuat();
  if (RiseBeats == 0)
  {
    RiseFX = GetWorld()->SpawnActor<APillarBurst>(Base,Frame.Rotator());
    if (Rise) UGameplayStatics::PlaySoundAtLocation(this,Rise,Base,bIntermediate ? .24f : .55f,.9f);
  }
  const FVector Along = Frame.GetAxisX();
  const FVector Across = Frame.GetAxisY();
  constexpr float MainStart = .035f, FrontStart = .07f;
  const float Next = Reach * FMath::SmoothStep(MainStart,.17f,Phase);
  if (!bStruck && Next > Extended)
  {
    FCollisionQueryParams Query(SCENE_QUERY_STAT(StoneLance),false,GetOwner());
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit,Base+Strike*FMath::Max(6.f,Extended),
        Base+Strike*FMath::Max(6.f,Next),Frame,ECC_Visibility,
        FCollisionShape::MakeBox(FVector(PillarPitch*.46,39.,3.)),Query))
    {
      bStruck = true;
      if (auto* Enemy = Cast<AFireSentry>(Hit.GetActor()))
      {
        if (Enemy->PopUp())
        {
          // Stop at the edge of the capsule so the runner can land and the snap has a clear path.
          Reach = FMath::Max(6.,FVector::Distance(Base,Hit.Location)-10.);
          SetLifeSpan(1.4f);
        }
        else if (Normal.Z >= .8) Enemy->KnockAway(Base-Path[0],AFireSentry::ELaunch::Floor);
        else Enemy->KnockAway(Strike,AFireSentry::ELaunch::Wall);
        if (Rise) UGameplayStatics::PlaySoundAtLocation(this,Rise,Hit.ImpactPoint,.85f,.72f);
      }
      else Reach = FVector::Distance(Base,Hit.Location);
    }
  }
  Extended = FMath::Min(Next,Reach);
  // Three flat tops follow the wave in order, keeping a constant footprint as they rise.
  const float Rear = Reach*.72f*FMath::SmoothStep(0.f,.13f,Phase);
  const float Front = Reach*(bIntermediate ? .93f : .81f)*FMath::SmoothStep(FrontStart,.19f,Phase);
  const float Heights[] = {Extended,Rear,Front};
  const float Offsets[] = {0.f,-PillarPitch,PillarPitch};
  const float Widths[] = {94.f,78.f,86.f};
  constexpr float Starts[] = {0.f,MainStart,FrontStart};
  constexpr int32 Order[] = {1,0,2};
  while (RiseBeats < (bForest ? 1 : 3) && Phase >= Starts[RiseBeats])
  {
    const int32 I = bForest ? 0 : Order[RiseBeats];
    if (auto* FX = RiseFX.Get())
      FX->Emit(Base+Along*Offsets[I],Widths[I]*.5f,RiseBeats,!bIntermediate);
    ++RiseBeats;
  }
  for (int32 I=0; I<(bForest ? 1 : Spikes.Num()); ++I)
  {
    auto* Spike = Spikes[I].Get();
    if (!Spike->GetStaticMesh()) continue;
    const double Size = Heights[I];
    Spike->SetVisibility(Size>1.);
    if (!Spike->IsVisible()) continue;
    const FVector Center = Base + Along*Offsets[I] + Strike*(Size*.5);
    const FBox Bounds=Spike->GetStaticMesh()->GetBoundingBox();
    const FVector Scale=FVector(PillarPitch-2.,Widths[I],Size)/Bounds.GetSize();
    Spike->SetWorldTransform(FTransform(Frame,Center-Frame.RotateVector(Bounds.GetCenter()*Scale),Scale));
    if (Phase >= .19f && !Spike->IsCollisionEnabled())
    {
      Spike->SetGenerateOverlapEvents(false);
      Spike->SetCollisionProfileName(TEXT("BlockAllDynamic"));
      Spike->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    }
  }
  Crest->SetWorldLocation(Base+Strike*(Extended+3.));
  // Two blue filaments climb the exposed rear corners as the crest passes.
  for (int32 I=0; I<Bolts.Num(); ++I)
  {
    auto* Bolt = Bolts[I].Get();
    if (Phase >= .31f) { Bolt->SetVisibility(false); continue; }
    if (!Bolt->IsVisible())
    {
      if (auto* FX = Bolt->CreateDynamicMaterialInstance(0))
      {
        FX->SetScalarParameterValue(TEXT("Born"),GetWorld()->GetTimeSeconds());
        FX->SetScalarParameterValue(TEXT("Ice"),1.f);
        FX->SetScalarParameterValue(TEXT("Seed"),I*.43f);
      }
      Bolt->SetVisibility(true);
    }
    const double Sign = I ? 1. : -1.;
    const FVector Foot = bForest ? Base+Across*(Sign*41.) : Base-Along*(PillarPitch*1.55)+Across*(Sign*33.);
    const FVector Top = bForest ? Base+Strike*(Extended+8.) :
        Base-Along*(PillarPitch*.52)+Across*(Sign*53.)+Strike*(FMath::Max(Rear,Extended)+16.);
    Bolt->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Top-Foot,-Along+Across*Sign).ToQuat(),
        (Foot+Top)*.5,FVector((Top-Foot).Size()*.01,.48,1.)));
  }
  // Keep the stones for this level without per-frame work or further hits.
  if (Phase >= .34f)
  {
    SetActorTickEnabled(ChainDelay > 0.f);
    Crest->DestroyComponent();
    Trail->DestroyComponent();
    for (auto& Bolt : Bolts) Bolt->DestroyComponent();
    Bolts.Empty();
    CrestFX = nullptr;
    Path.Empty();
  }
}

void AWallSpike::IgniteNeighbors(FVector Impact)
{
  // The actor origin is the hand contact, potentially metres from the stones.
  constexpr double Radius = 350.;
  FCollisionQueryParams Cover(SCENE_QUERY_STAT(SpikeChain),false,this);
  for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It) Cover.AddIgnoredActor(*It);
  for (TActorIterator<AWallSpike> It(GetWorld()); It; ++It)
  {
    auto* Other = *It;
    if (Other == this || Other->ChainDelay > 0.f || !Other->GetActorEnableCollision()) continue;
    double Best = Radius;
    bool bFound = false;
    for (const auto& Part : Other->Spikes)
    {
      if (!Part->IsQueryCollisionEnabled()) continue;
      FVector Point = Impact;
      const double Distance = Part->GetClosestPointOnCollision(Impact,Point);
      if (Distance < 0. || Distance > Best) continue;
      FHitResult Block;
      if (GetWorld()->LineTraceSingleByChannel(Block,Impact,Point,ECC_Visibility,Cover) &&
          Block.GetActor() != Other) continue;
      Best = Distance;
      bFound = true;
      Other->ChainPoint = Point;
      Other->ChainNormal = (Impact-Point).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
    }
    if (bFound)
    {
      Other->ChainDelay = .16f;
      Other->SetActorTickEnabled(true);
    }
    else if (Other == NextInRow.Get() && Other->Path.Num() >= 2 && !Other->Spikes[0]->IsQueryCollisionEnabled())
    {
      // A snap can catch the first site while the next one is still rising.
      const FVector Point = Other->Path.Last()+Other->Strike*FMath::Min(85.f,Other->Reach*.7f);
      if (FVector::DistSquared(Impact,Point) > Radius*Radius ||
          GetWorld()->LineTraceTestByChannel(Impact,Point,ECC_Visibility,Cover)) continue;
      Other->ChainPoint = Point;
      Other->ChainNormal = (Impact-Point).GetSafeNormal();
      Other->ChainDelay = FMath::Max(.16f,Other->Travel+.22f-Other->Age);
    }
  }
}

bool AWallSpike::IsSolid() const
{
  return !IsActorBeingDestroyed() && GetActorEnableCollision() && !Spikes.IsEmpty() &&
      Spikes[0]->IsVisible() && Spikes[0]->IsQueryCollisionEnabled();
}

bool AWallSpike::GetAxis(FVector& OutRoot, FVector& OutTip) const
{
  if (!IsSolid() || !Spikes[0]->GetStaticMesh()) return false;
  const FBox Box = Spikes[0]->GetStaticMesh()->GetBoundingBox();
  const FVector Center = Box.GetCenter();
  const FTransform& Pose = Spikes[0]->GetComponentTransform();
  OutRoot = Pose.TransformPosition(FVector(Center.X,Center.Y,Box.Min.Z));
  OutTip = Pose.TransformPosition(FVector(Center.X,Center.Y,Box.Max.Z));
  return true;
}

void AWallSpike::Shatter(const FHitResult& Hit, bool bSnapBlast)
{
  if (IsActorBeingDestroyed() || !GetActorEnableCollision()) return;
  SetActorEnableCollision(false);
  if (bSnapBlast) IgniteNeighbors(Hit.ImpactPoint);
  if (AActor* Debris = AAlchemyWall::CreateDebris(*GetWorld(), Hit.ImpactPoint))
  {
    for (int32 I = 0; I < Spikes.Num(); ++I)
    {
      const auto* Spike = Spikes[I].Get();
      if (!Spike->IsVisible() || !Spike->GetStaticMesh()) continue;
      const FBox Bounds = Spike->GetStaticMesh()->GetBoundingBox();
      const FTransform Pose = Spike->GetComponentTransform();
      const int32 Count = I == 0 ? 10 : 5;
      for (int32 J = 0; J < Count; ++J)
      {
        const double T = (J + .5) / Count;
        const double Angle = J * 2.4;
        const double Radius = Bounds.GetExtent().X * .63;
        const FVector Local(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),Bounds.Min.Z+T*Bounds.GetSize().Z);
        const double Width = Pose.GetScale3D().Y * .34;
        const double Height = Pose.GetScale3D().Z * Bounds.GetSize().Z / (100.*Count);
        AAlchemyWall::ThrowFragment(*Debris,Hit,Pose.GetRotation(),Pose.TransformPosition(Local),
                                    FVector(Width,Width,Height),false);
      }
    }
    if (bSnapBlast)
    {
      auto* Blast = NewObject<USpikeBlast>(Debris);
      Blast->RegisterComponent();
      Blast->Start(Hit.ImpactPoint);
    }
  }
  Destroy();
}

USpikeBlast::USpikeBlast()
{
  PrimaryComponentTick.bCanEverTick = true;
  PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void USpikeBlast::Start(FVector Impact)
{
  constexpr double BlastRadius = 250.;
  FCollisionQueryParams Cover(SCENE_QUERY_STAT(SpikeBlastCover),false,GetOwner());
  TArray<AFireSentry*> Nearby;
  for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It)
  {
    Cover.AddIgnoredActor(*It);
    if (!It->IsDefeated() && FVector::DistSquared(Impact,It->GetActorLocation()-FVector::UpVector*42.) <= FMath::Square(BlastRadius))
      Nearby.Add(*It);
  }
  for (auto* Enemy : Nearby)
  {
    const FVector Center = Enemy->GetActorLocation()-FVector::UpVector*42.;
    if (!GetWorld()->LineTraceTestByChannel(Impact,Center,ECC_Visibility,Cover))
      Enemy->KnockAway(Center-Impact);
  }

  TInlineComponentArray<UStaticMeshComponent*> Pieces(GetOwner());
  Flying.Reserve(Pieces.Num());
  for (auto* Rock : Pieces)
  {
    if (!Rock->IsSimulatingPhysics()) continue;
    Rock->SetPhysicsLinearVelocity(Rock->GetPhysicsLinearVelocity()*1.45);
    const float Radius = FMath::Clamp(Rock->Bounds.BoxExtent.GetMin()*.8,1.,14.);
    Flying.Add(FShard{Rock,Rock->GetComponentLocation(),Radius});
  }
}

void USpikeBlast::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
  Super::TickComponent(DeltaTime,TickType,TickFunction);
  // Physics-only chips do not overlap the query-only sentry capsules. Sweep the
  // actual Chaos displacement once per frame, retiring each chip at first contact.
  FCollisionQueryParams Query(SCENE_QUERY_STAT(SpikeFragment),false,GetOwner());
  for (int32 I=Flying.Num()-1; I>=0; --I)
  {
    auto& Shard = Flying[I];
    auto* Rock = Shard.Mesh.Get();
    if (!Rock || Rock->GetPhysicsLinearVelocity().SizeSquared() < FMath::Square(120.))
    {
      Flying.RemoveAtSwap(I);
      continue;
    }
    const FVector Current = Rock->GetComponentLocation();
    const FVector Travel = Current-Shard.Previous;
    if (Travel.IsNearlyZero()) continue;
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit,Shard.Previous,Current,FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeSphere(Shard.Radius),Query))
    {
      if (auto* Enemy = Cast<AFireSentry>(Hit.GetActor()); Enemy && !Enemy->IsDefeated())
      {
        if (Enemy->RegisterSnap()) Enemy->LaunchRagdoll(Travel,AFireSentry::ELaunch::Wall);
      }
      Flying.RemoveAtSwap(I);
    }
    else Shard.Previous = Current;
  }
  if (Flying.IsEmpty()) SetComponentTickEnabled(false);
}
