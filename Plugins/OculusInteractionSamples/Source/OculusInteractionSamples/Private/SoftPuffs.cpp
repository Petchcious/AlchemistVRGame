#include "SoftPuffs.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

void FSoftPuffs::Init(AActor& Owner, UStaticMesh* Plane, UMaterialInterface* Material, int32 Count)
{
  if (!Plane || !Material || !Planes.IsEmpty())
  {
    return;
  }
  for (int32 Index = 0; Index < Count; ++Index)
  {
    auto* Mesh = NewObject<UStaticMeshComponent>(&Owner);
    Mesh->SetupAttachment(Owner.GetRootComponent());
    Mesh->SetUsingAbsoluteLocation(true);
    Mesh->SetUsingAbsoluteRotation(true);
    Mesh->SetUsingAbsoluteScale(true);
    Mesh->SetStaticMesh(Plane);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Mesh->SetVisibility(false);
    auto* Look = UMaterialInstanceDynamic::Create(Material, Mesh);
    Look->SetScalarParameterValue(TEXT("Seed"), Index * .37f);
    Mesh->SetMaterial(0, Look);
    Mesh->RegisterComponent();
    Planes.Add(Mesh);
    Looks.Add(Look);
  }
  Puffs.SetNum(Count);
}

void FSoftPuffs::Emit(const FPuff& Puff, const FLinearColor& Color)
{
  int32 Slot = INDEX_NONE;
  float Oldest = -1.f;
  for (int32 Index = 0; Index < Puffs.Num(); ++Index)
  {
    const float Used = Puffs[Index].Life > 0.f ? Puffs[Index].Age / Puffs[Index].Life : 2.f;
    if (Used > Oldest)
    {
      Oldest = Used;
      Slot = Index;
    }
  }
  if (Slot != INDEX_NONE)
  {
    Puffs[Slot] = Puff;
    Looks[Slot]->SetVectorParameterValue(TEXT("Color"), Color);
  }
}

void FSoftPuffs::Update(float DeltaSeconds, const FVector& Eye)
{
  for (int32 Index = 0; Index < Puffs.Num(); ++Index)
  {
    FPuff& Puff = Puffs[Index];
    if (Puff.Life <= 0.f)
    {
      continue;
    }
    Puff.Age += DeltaSeconds;
    const float T = Puff.Age / Puff.Life;
    if (T >= 1.f)
    {
      Puff.Life = 0.f;
      Planes[Index]->SetVisibility(false);
      continue;
    }
    Puff.Location += Puff.Velocity * DeltaSeconds;
    const FVector ToEye = (Eye - Puff.Location).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    Planes[Index]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(ToEye).ToQuat(), Puff.Location,
        FVector(FMath::Lerp(Puff.StartSize, Puff.EndSize, FMath::Sqrt(T)) * .01f)));
    Looks[Index]->SetScalarParameterValue(TEXT("Opacity"),
        Puff.Opacity * FMath::SmoothStep(0.f, .15f, T) * (1.f - FMath::SmoothStep(.35f, 1.f, T)));
    Planes[Index]->SetVisibility(true);
  }
}

int32 FSoftPuffs::CountActive() const
{
  int32 Count = 0;
  for (const FPuff& Puff : Puffs)
  {
    Count += Puff.Life > 0.f;
  }
  return Count;
}
