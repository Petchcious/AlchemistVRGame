#include "SnapBolt.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr float LastLight = .31f;  // End of the third light, same as in M_SnapBolt.
}

ASnapBolt::ASnapBolt()
{
  PrimaryActorTick.bCanEverTick = true;
  // After the shot has moved, so the line never trails behind it.
  PrimaryActorTick.TickGroup = TG_PostUpdateWork;
  SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Hand")));
  static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
  static ConstructorHelpers::FObjectFinder<UMaterialInterface> Bolt(TEXT("/Game/Gloves/M_SnapBolt.M_SnapBolt"));
  Line = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Line"));
  Line->SetupAttachment(GetRootComponent());
  Line->SetStaticMesh(Plane.Object);
  Line->SetMaterial(0, Bolt.Object);
  Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Line->SetCastShadow(false);
  Line->SetVisibility(false);
  Line->SetTranslucentSortPriority(4);
}

ASnapBolt* ASnapBolt::Strike(UWorld& World, FVector From, bool bIce, float Seed, const ASnapBolt* Before)
{
  auto* Bolt = World.SpawnActor<ASnapBolt>(From, FRotator::ZeroRotator);
  if (!Bolt) return nullptr;
  Bolt->Tip = From;
  Bolt->Born = Before ? Before->Born : World.GetTimeSeconds();
  Bolt->LineLook = Bolt->Line->CreateDynamicMaterialInstance(0);
  if (Bolt->LineLook)
  {
    Bolt->LineLook->SetScalarParameterValue(TEXT("Born"), Bolt->Born);
    Bolt->LineLook->SetScalarParameterValue(TEXT("Ice"), bIce ? 1.f : 0.f);
    Bolt->LineLook->SetScalarParameterValue(TEXT("Seed"), Seed);
  }
  Bolt->SetLifeSpan(3.f);  // Land() shortens this.
  Bolt->Face();
  return Bolt;
}

void ASnapBolt::Warm(UWorld& World, FVector Around)
{
  const FVector Below = Around - FVector::UpVector * 20000.;
  if (auto* Bolt = Strike(World, Below, false, 0.f))
  {
    Bolt->Reach(Below + FVector::ForwardVector * 100.);
    Bolt->Face();
  }
}

void ASnapBolt::Land()
{
  if (bLanded) return;
  bLanded = true;
  const float Age = GetWorld()->GetTimeSeconds() - Born;
  if (LineLook) LineLook->SetScalarParameterValue(TEXT("End"), Age);
  SetLifeSpan(FMath::Max(LastLight, Age + .09f) - Age + .02f);
}

void ASnapBolt::Tick(float DeltaSeconds)
{
  Super::Tick(DeltaSeconds);
  Face();
}

void ASnapBolt::Face()
{
  const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
  if (!Camera) return;
  const FVector Hand = GetActorLocation();
  const FVector ToEye = Camera->GetCameraLocation() - Hand;
  const FVector Way = Tip - Hand;
  const double Length = Way.Size();
  if (!LineLook || Length < 1.)
  {
    Line->SetVisibility(false);
    return;
  }
  // The sheet turns around the line until it looks at the eye.
  const FVector Along = Way / Length;
  const double Near = -(ToEye | Along);
  const FVector Side = ToEye + Along * Near;
  const double Off = FMath::Max(Side.Size(), 8.);
  // Room for forks at the far end, where the same angle covers more ground.
  const double Reach = FMath::Sqrt(FMath::Square(FMath::Max(FMath::Abs(Near), FMath::Abs(Near + Length))) + Off * Off);
  const double Wide = FMath::Clamp(Reach * .33, 20., 220.);
  Line->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Along, Side.SizeSquared() > .01 ? Side : FVector::UpVector).ToQuat(),
      Hand + Way * .5, FVector(Length * .01, Wide * .01, 1.)));
  LineLook->SetScalarParameterValue(TEXT("Len"), Length);
  LineLook->SetScalarParameterValue(TEXT("Wide"), Wide);
  LineLook->SetScalarParameterValue(TEXT("Near"), Near);
  LineLook->SetScalarParameterValue(TEXT("Off"), Off);
  Line->SetVisibility(true);
}
