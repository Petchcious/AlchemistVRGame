#include "StoneTechnique.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "PillarBurst.h"
#include "StonePrison.h"
#include "WallSpike.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AStoneTechnique::AStoneTechnique()
{
  PrimaryActorTick.bCanEverTick=true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Foot")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sigil(TEXT("/Game/Inventory/MI_CircleStone.MI_CircleStone"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Rumble(TEXT("/Game/Gloves/S_WallRise.S_WallRise"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Crunch(TEXT("/Game/Gloves/S_PillarBurst.S_PillarBurst"));
  static ConstructorHelpers::FObjectFinder<USoundBase> Chime(TEXT("/Game/Gloves/S_AlchemyClap.S_AlchemyClap"));
  Block=Cube.Object;
  Tip=Cone.Object;
  Rock=Stone.Object;
  Rise=Rumble.Object;
  Slam=Crunch.Object;
  Seal=Chime.Object;
  Ring=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sigil"));
  Ring->SetupAttachment(GetRootComponent());
  Ring->SetStaticMesh(Plane.Object);
  Ring->SetMaterial(0,Sigil.Object);
  Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Ring->SetCastShadow(false);
  Ring->SetRelativeLocation(FVector(0,0,2));
}

bool AStoneTechnique::CastAt(AActor& Caster,const FAlchemyRecipe& Recipe,const FHitResult& Ground,FVector Eye,FVector Look)
{
  using R=EAlchemyRecipe;
  const bool Wall=FMath::Abs(Ground.ImpactNormal.Z)<.3;
  if (!Wall && Ground.ImpactNormal.Z<.8) return false;
  const FVector Out=Ground.ImpactNormal.GetSafeNormal2D();
  UWorld* World=Caster.GetWorld();
  const FVector Origin=Ground.ImpactPoint;
  const FVector Forward=Look.GetSafeNormal2D();
  FCollisionQueryParams Probe(SCENE_QUERY_STAT(StoneAim),false,&Caster);
  for (TActorIterator<AFireSentry> It(World); It; ++It) Probe.AddIgnoredActor(*It);
  struct FAim { AFireSentry* Enemy; FVector Foot, Socket; double Score; };
  TArray<FAim> Choices;
  for (TActorIterator<AFireSentry> It(World); It; ++It)
  {
    if (It->IsDefeated() || It->IsImprisoned() || It->IsAirborne()) continue;
    const FVector P=It->GetActorLocation();
    const double Distance=FVector::Dist2D(Origin,P);
    // When the headset points into the touched wall, use the corridor in either direction.
    const double Aim=Wall && (Forward|Out)<-.7 ? 1. : FVector::DotProduct((P-Eye).GetSafeNormal2D(),Forward);
    if (Distance<105. || Distance>1250. || Aim<.55 || FVector::Dist2D(Eye,P)<135.) continue;
    FHitResult Floor;
    if (!World->LineTraceSingleByChannel(Floor,P,P-FVector(0,0,165),ECC_Visibility,Probe) ||
        Floor.ImpactNormal.Z<.8 || Cast<AAlchemyWall>(Floor.GetActor()) || Cast<AWallSpike>(Floor.GetActor()) ||
        Cast<AStonePrison>(Floor.GetActor())) continue;
    FVector Socket=Origin+FVector(0,0,105);
    if (Wall)
    {
      // Find the actual wall panel opposite the chest, including recessed sections.
      const FVector Chest=Floor.ImpactPoint+FVector(0,0,105);
      const double Depth=(Chest-Origin)|Out;
      FHitResult Face;
      if (Depth<60. || Depth>900. ||
          !World->LineTraceSingleByChannel(Face,Chest,Chest-Out*(Depth+95.),ECC_Visibility,Probe) ||
          Face.bStartPenetrating || (Face.ImpactNormal|Out)<.9 || Face.Distance<60. ||
          FMath::Abs(Face.Distance-Depth)>90. || Cast<AAlchemyWall>(Face.GetActor()) ||
          Cast<AWallSpike>(Face.GetActor()) || Cast<AStonePrison>(Face.GetActor()) ||
          Face.GetComponent()->IsSimulatingPhysics()) continue;
      Socket=Face.ImpactPoint;
      if (FVector::Dist2D(Eye,FMath::ClosestPointOnSegment(Eye,Socket,Chest))<75.) continue;
    }
    else if (FMath::Abs(Floor.ImpactPoint.Z-Origin.Z)>30. ||
             World->LineTraceTestByChannel(Socket,P-FVector(0,0,30),ECC_Visibility,Probe)) continue;
    Choices.Add(FAim{*It,Floor.ImpactPoint,Socket,Distance+1250.*(1.-Aim)});
  }
  Choices.Sort([](const FAim& A,const FAim& B){ return A.Score<B.Score; });
  FActorSpawnParameters Params;
  Params.Owner=&Caster;
  int32 Count=0;
  for (const FAim& Pick : Choices)
  {
    const bool Spear=Recipe.Spell==R::StoneSpear;
    const bool Group=Recipe.Spell==R::GrandPrison;
    const FVector Axis=Wall ? Out : (Pick.Foot-Origin).GetSafeNormal2D();
    const FVector At=Spear ? Pick.Socket-FVector(0,0,105)+Axis*(Wall ? 20. : 0.) : Pick.Foot;
    double Length=1250.;
    if (Spear)
    {
      const FVector Start=At+FVector(0,0,105);
      FHitResult Stop;
      if (World->SweepSingleByChannel(Stop,Start,Start+Axis*Length,FQuat::Identity,ECC_Visibility,
          FCollisionShape::MakeSphere(14.f),Probe)) Length=Stop.Distance;
      if (Length<FVector::Dist2D(At,Pick.Foot)-22.) continue;
    }
    auto* Effect=World->SpawnActor<AStoneTechnique>(At,Axis.Rotation(),Params);
    if (!Effect) continue;
    if (Group && !AStonePrison::Capture(Caster,*Pick.Enemy,At))
    {
      Effect->Destroy();
      continue;
    }
    Effect->Range=Length;
    if (Wall)
    {
      Effect->WallDepth=FVector::Dist2D(Pick.Foot,Pick.Socket);
      const auto Frame=Effect->GetActorTransform();
      Effect->SocketLocal=Frame.InverseTransformPosition(Pick.Socket+Out*3.);
      Effect->TouchLocal=Frame.InverseTransformPosition(Origin+Out*3.);
    }
    Effect->Build(Recipe);
    if (Group)
    {
      if (Count==0) UGameplayStatics::PlaySoundAtLocation(Effect,Effect->Seal,At,.52f,.72f);
      if (++Count==5) break;
      continue;
    }
    Pick.Enemy->BraceForWave(.55f);
    return true;
  }
  return Count>0;
}

void AStoneTechnique::Build(const FAlchemyRecipe& Recipe)
{
  using R=EAlchemyRecipe;
  Spell=Recipe.Spell;
  if (auto* Mat=Ring->CreateDynamicMaterialInstance(0))
  {
    Mat->SetVectorParameterValue(TEXT("Color"),Recipe.Color);
    Mat->SetScalarParameterValue(TEXT("Glow"),5.f);
  }
  auto Add=[&](FVector Center,FVector Size,FRotator Angle=FRotator::ZeroRotator,bool Point=false)
  {
    auto* Mesh=NewObject<UStaticMeshComponent>(this);
    Mesh->SetupAttachment(GetRootComponent());
    Mesh->SetStaticMesh(Point ? Tip : Block);
    Mesh->SetMaterial(0,Rock);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetRelativeTransform(FTransform(Angle,Center,Size*.01));
    Mesh->RegisterComponent();
    Parts.Add(Mesh);
    Rest.Add(Center);
  };
  float Pitch=1.f;
  if (Spell==R::StoneSpear)
  {
    Add(FVector(-50,0,105),FVector(92,16,16),FRotator(0,0,45));
    Add(FVector(0,0,105),FVector(38,38,80),FRotator(-90,0,0),true);
    Pitch=1.55f;
  }
  else if (Spell==R::StoneGolem)
  {
    // Forearm, palm, four staggered knuckles, curled fingers and opposed thumb.
    Add(FVector(0,0,-96),FVector(68,79,155));
    Add(FVector(0,0,-18),FVector(77,111,74));
    for (int32 I=0; I<4; ++I)
    {
      const double Y=26.*I-39.;
      Add(FVector(-10,Y,23.-.18*FMath::Abs(Y)),FVector(65,24,34),FRotator(7,0,0));
      Add(FVector(29,Y,5),FVector(26,24,38),FRotator(-18,0,0));
    }
    Add(FVector(42,-29,-12),FVector(34,67,31),FRotator(0,-15,24));
    Pitch=.68f;
  }
  else if (Spell==R::StoneGuillotine)
  {
    for (int32 Side : {-1,1})
      for (int32 I=0; I<3; ++I)
        Add(FVector(0,Side*112.,30.+60.*I),FVector(128.-8.*I,34.+I*4.,58.));
    Pitch=1.08f;
  }
  else Pitch=.9f;
  if (WallDepth>0.)
  {
    Ring->SetRelativeLocation(TouchLocal);
    Ring->SetRelativeRotation(FRotator(-90,0,0));
    if (Spell!=R::GrandPrison) Age=-.16f;
  }
  UGameplayStatics::PlaySoundAtLocation(this,Rise,Ring->GetComponentLocation(),Spell==R::GrandPrison ? .23f : .65f,Pitch);
  for (auto& Part : Parts) Part->SetVisibility(false);
}

void AStoneTechnique::Strike(double From,double To)
{
  using R=EAlchemyRecipe;
  const bool Spear=Spell==R::StoneSpear;
  const FVector Center=GetActorLocation()+FVector(0,0,105);
  const FVector Axis=GetActorForwardVector();
  FCollisionQueryParams Probe(SCENE_QUERY_STAT(StoneStrike),false,this);
  Probe.AddIgnoredActor(GetOwner());
  for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It) Probe.AddIgnoredActor(*It);
  for (TActorIterator<AFireSentry> It(GetWorld()); It; ++It)
  {
    if (It->IsDefeated() || It->IsAirborne() || It->IsImprisoned()) continue;
    const FVector Chest=It->GetActorLocation()-FVector(0,0,30);
    const FVector Nearest=!Spear ? Center : FMath::ClosestPointOnSegment(Chest,Center+Axis*From,Center+Axis*To);
    if (FVector::Dist(Chest,Nearest)>(Spear ? 52. : 86.) ||
        GetWorld()->LineTraceTestByChannel(Center,Chest,ECC_Visibility,Probe)) continue;
    const bool Lift=Spell==R::StoneGolem && WallDepth==0.;
    if (Spell==R::StoneGolem && WallDepth>0.)
      It->KnockAway(Axis*2100.,AFireSentry::ELaunch::Golem);
    else It->KnockAway(Axis,Lift ? AFireSentry::ELaunch::Floor : AFireSentry::ELaunch::Wall);
    if (auto* Dust=GetWorld()->SpawnActor<APillarBurst>(Chest,FRotator::ZeroRotator))
      Dust->Impact(Chest,Lift ? FVector::UpVector : Axis,Spear ? .35f : 1.f,true);
  }
}

void AStoneTechnique::Tick(float Dt)
{
  Super::Tick(Dt);
  if (!IsValid(GetOwner())) { Destroy(); return; }
  using R=EAlchemyRecipe;
  const float Previous=FMath::Max(0.f,Age);
  Age+=Dt;
  if (WallDepth>0.)
  {
    const float T=Spell==R::GrandPrison ? Age : Age+.16f;
    Ring->SetRelativeLocation(FMath::Lerp(TouchLocal,SocketLocal,FMath::SmoothStep(0.f,.16f,T)));
    if (Age<0.f) return;
  }
  const bool Spear=Spell==R::StoneSpear;
  const bool Fist=Spell==R::StoneGolem;
  const float Impact=Fist ? .21f : .38f;
  const float Life=Spear ? float(Range/2350.)+.12f : .88f;
  const float Fade=1.f-FMath::SmoothStep(Life-.2f,Life,Age);
  Ring->SetRelativeRotation(WallDepth>0. ? FRotator(-90,0,Age*260.) : FRotator(0,Age*260.,0));
  Ring->SetRelativeScale3D(FVector((1.1+FMath::SmoothStep(0.f,.4f,Age)*1.35)*FMath::Max(.001f,Fade)));
  if (Spear)
  {
    const double End=FMath::Min(Range,Age*2350.);
    const double Start=FMath::Min(Range,Previous*2350.);
    if (End>Start) Strike(Start,End);
    for (int32 I=0; I<Parts.Num(); ++I)
    {
      auto* Mesh=Parts[I].Get();
      Mesh->SetVisibility(End>(I ? 45. : 130.));
      Mesh->SetRelativeLocation(FVector(End-(I ? 40. : 125.),0,105));
      Mesh->SetRelativeRotation(I ? FRotator(-90,0,0) : FRotator(0,0,Age*900.));
    }
    Ring->SetRelativeRotation(FRotator(-90,0,Age*540.));
    Ring->SetRelativeLocation(FVector(WallDepth>0. ? FMath::Max(SocketLocal.X,End-79.) : End-79.,0,105));
    Ring->SetRelativeScale3D(FVector(.73*FMath::Max(.001f,Fade)));
    if (Start<Range && End>=Range)
      UGameplayStatics::PlaySoundAtLocation(this,Slam,GetActorLocation()+GetActorForwardVector()*End,.42f,1.48f);
  }
  else if (Fist || Spell==R::StoneGuillotine)
  {
    const double RiseAlpha=FMath::SmoothStep(0.f,Fist ? .29f : .22f,Age)*Fade;
    const double Close=FMath::SmoothStep(.24f,.4f,Age);
    for (int32 I=0; I<Parts.Num(); ++I)
    {
      auto* Mesh=Parts[I].Get();
      Mesh->SetVisibility(true);
      if (WallDepth>0. && Fist)
      {
        // Turn the uppercut sideways and grow its forearm from the source panel.
        const FRotator Turn(-90,0,0);
        const double Extension=FMath::SmoothStep(0.f,Impact,Age)*Fade;
        const double Anchor=-WallDepth;
        const double Palm=Anchor-43.+Extension*(WallDepth+32.);
        if (I==0)
        {
          const double Length=FMath::Max(.1,Palm-Anchor-25.);
          Mesh->SetRelativeRotation(Turn);
          Mesh->SetRelativeScale3D(FVector(.68,.79,Length*.01));
          Mesh->SetRelativeLocation(FVector(Anchor+Length*.5,0,105));
          Mesh->SetVisibility(Length>1.);
        }
        else
        {
          if (Previous==0.f) Mesh->SetRelativeRotation(Turn.Quaternion()*Mesh->GetRelativeRotation().Quaternion());
          Mesh->SetRelativeLocation(FVector(Palm,0,105)+Turn.RotateVector(Rest[I]));
        }
      }
      else if (WallDepth>0.)
      {
        const double Gap=FMath::Lerp(FMath::Min(112.,WallDepth-20.),23.,Close);
        Mesh->SetRelativeRotation(FRotator(0,90,0));
        Mesh->SetRelativeLocation(FVector(I<3 ? -Gap : Gap,0,30.+60.*(I%3)-182.*(1.-RiseAlpha)));
      }
      else if (!Fist)
        Mesh->SetRelativeLocation(FVector(0,(I<3 ? -1. : 1.)*(112.-89.*Close),30.+60.*(I%3)-182.*(1.-RiseAlpha)));
      else
        Mesh->SetRelativeLocation(Rest[I]+FVector(0,0,236.*RiseAlpha-45.));
    }
    if (!bHit && Age>=Impact)
    {
      bHit=true;
      Strike(0.,0.);
      UGameplayStatics::PlaySoundAtLocation(this,Slam,GetActorLocation(),.82f,Fist ? .64f : 1.28f);
      if (auto* Dust=GetWorld()->SpawnActor<APillarBurst>(GetActorLocation(),FRotator::ZeroRotator))
      {
        if (WallDepth>0. && Fist) Dust->Impact(Ring->GetComponentLocation(),GetActorForwardVector(),1.f,false);
        else Dust->Emit(GetActorLocation(),Fist ? 68.f : 52.f,0,true);
      }
    }
  }
  if (Age>=Life) Destroy();
}
