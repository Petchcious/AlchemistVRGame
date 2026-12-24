#include "StonePrison.h"
#include "AlchemyWall.h"
#include "FireSentry.h"
#include "PillarBurst.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AStonePrison::AStonePrison()
{
  PrimaryActorTick.bCanEverTick = true;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Foot")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rock(TEXT("/Game/Gloves/M_AlchemyStone.M_AlchemyStone"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Circle(TEXT("/Game/Inventory/MI_CircleGeneric.MI_CircleGeneric"));
  for (int32 I=0; I<8; ++I)
  {
    auto* Stone=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Clasp%d"),I));
    Stone->SetupAttachment(GetRootComponent());
    Stone->SetStaticMesh(Cube.Object);
    Stone->SetMaterial(0,Rock.Object);
    Stone->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Stone->SetGenerateOverlapEvents(false);
    Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stone->SetVisibility(false);
    Stones.Add(Stone);
  }
  Seal=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Seal"));
  Seal->SetupAttachment(GetRootComponent());
  Seal->SetStaticMesh(Plane.Object);
  Seal->SetMaterial(0,Circle.Object);
  Seal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Seal->SetRelativeLocation(FVector(0,0,2));
  Seal->SetRelativeScale3D(FVector(1.65));
  Seal->SetCastShadow(false);
}

AStonePrison* AStonePrison::Capture(AActor& Caster, AFireSentry& Enemy, FVector Base)
{
  if (Enemy.IsDefeated() || Enemy.IsAirborne() || Enemy.IsImprisoned() ||
      FVector::Dist2D(Base,Enemy.GetActorLocation())>28.) return nullptr;
  FActorSpawnParameters Params;
  Params.Owner=&Caster;
  auto* Cage=Caster.GetWorld()->SpawnActor<AStonePrison>(Base,Enemy.GetActorRotation(),Params);
  if (!Cage) return nullptr;
  Cage->Captive=&Enemy;
  Enemy.Prison=Cage;
  Enemy.RushTime=Enemy.BraceTime=0.f;
  Enemy.bCharging=false;
  Enemy.RefreshStacks();
  Enemy.UntilShot=FMath::Max(Enemy.UntilShot,2.f);
  if (auto* Mat=Cage->Seal->CreateDynamicMaterialInstance(0))
  {
    Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.025f,1.f,.29f));
    Mat->SetScalarParameterValue(TEXT("Glow"),3.f);
  }
  if (auto* Dust=Caster.GetWorld()->SpawnActor<APillarBurst>(Base,FRotator::ZeroRotator))
    Dust->Emit(Base,52.f,0,true);
  return Cage;
}

void AStonePrison::Tick(float Dt)
{
  Super::Tick(Dt);
  Age+=Dt;
  if (!Captive.IsValid() || Captive->IsDefeated() || !IsValid(GetOwner()) || Age>=12.f)
  {
    Destroy();
    return;
  }
  Seal->SetRelativeRotation(FRotator(0,Age*32.,0));
  if (Age-Dt>.4f && Age<11.65f) return;
  const double Release=FMath::SmoothStep(11.65f,12.f,Age);
  for (int32 I=0; I<Stones.Num(); ++I)
  {
    auto* Stone=Stones[I].Get();
    const FRotator Facing(0,45.*I,0);
    const double Rise=FMath::SmoothStep(0.f,.28f,Age-.035f*(I%4))*(1.-Release);
    const double Height=Rise*(I%2 ? 134. : 121.);
    const FVector Center=Facing.Vector()*(58.-24.*Rise)+FVector(0,0,Height*.5);
    Stone->SetWorldTransform(FTransform(GetActorQuat()*Facing.Quaternion(),
        GetActorTransform().TransformPosition(Center),FVector(.24,.345,FMath::Max(.001,Height*.01))));
    Stone->SetVisibility(Height>1.);
    if (Height>10. && !Stone->IsCollisionEnabled()) Stone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
  }
}

void AStonePrison::Shatter(const FHitResult& Hit, FVector Punch)
{
  if (IsActorBeingDestroyed()) return;
  SetActorEnableCollision(false);
  const bool Struck=!Punch.IsNearlyZero();
  const FVector Away=(GetActorLocation()-Hit.ImpactPoint).GetSafeNormal2D(UE_SMALL_NUMBER,-Hit.ImpactNormal);
  const FVector Launch=Struck ? Punch.GetSafeNormal()*(1500.+700.*FMath::SmoothStep(85.,320.,Punch.Size())) : Away;
  if (auto* Enemy=Captive.Get())
  {
    Enemy->Prison.Reset();
    Enemy->KnockAway(Launch,Struck ? AFireSentry::ELaunch::Punch : AFireSentry::ELaunch::Fire);
  }
  if (auto* Debris=AAlchemyWall::CreateDebris(*GetWorld(),Hit.ImpactPoint))
    for (const auto& Stone : Stones)
      for (int32 J=0; J<3; ++J)
        AAlchemyWall::ThrowFragment(*Debris,Hit,Stone->GetComponentQuat(),
            Stone->GetComponentLocation()+FVector(0,0,(J-1)*34.),FVector(.21,.28,.32),!Struck,
            Struck ? Launch : FVector::ZeroVector);
  if (auto* Dust=GetWorld()->SpawnActor<APillarBurst>(Hit.ImpactPoint,FRotator::ZeroRotator))
    Dust->Impact(Hit.ImpactPoint,Launch.GetSafeNormal(),1.f,true);
  Destroy();
}
