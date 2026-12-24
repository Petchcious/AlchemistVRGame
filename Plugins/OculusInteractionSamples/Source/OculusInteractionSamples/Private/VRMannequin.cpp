#include "VRMannequin.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"

void UVRMannequin::SolveLimb(FName Upper, FName Lower, FName End, FVector Target,
                             FVector Pole, bool bArm)
{
  const int32 A = GetBoneIndex(Upper);
  const int32 B = GetBoneIndex(Lower);
  const int32 C = GetBoneIndex(End);
  const int32 Pelvis = GetBoneIndex(TEXT("pelvis"));
  const FVector Start = Reference[A].GetLocation() +
      BoneSpaceTransforms[Pelvis].GetLocation() - Reference[Pelvis].GetLocation();
  const FVector First = Reference[B].GetLocation() - Reference[A].GetLocation();
  const FVector Second = Reference[C].GetLocation() - Reference[B].GetLocation();
  const FVector Reach = Target - Start;
  const FVector Axis = Reach.GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
  const double Stretch = bArm ? FMath::Clamp(Reach.Size() / (First.Size() + Second.Size()), 1.0, 1.35) : 1.0;
  const double L1 = First.Size() * Stretch;
  const double L2 = Second.Size() * Stretch;
  const double Distance = FMath::Clamp(Reach.Size(), FMath::Abs(L1 - L2) + 0.1, L1 + L2 - 0.1);
  const double Along = (Distance * Distance + L1 * L1 - L2 * L2) / (2 * Distance);
  const FVector Bend = FVector::VectorPlaneProject(Pole, Axis).GetSafeNormal();
  const FVector Elbow = Axis * Along + Bend * FMath::Sqrt(FMath::Max(0.0, L1 * L1 - Along * Along));
  const FQuat UpperRotation = FQuat::FindBetweenNormals(First.GetSafeNormal(), Elbow.GetSafeNormal()) *
      Reference[A].GetRotation();
  const FQuat LowerRotation = FQuat::FindBetweenNormals(Second.GetSafeNormal(),
      (Axis * Distance - Elbow).GetSafeNormal()) * Reference[B].GetRotation();
  const int32 Parent = GetBoneIndex(GetParentBone(Upper));
  BoneSpaceTransforms[A].SetRotation(Reference[Parent].GetRotation().Inverse() * UpperRotation);
  BoneSpaceTransforms[B].SetRotation(UpperRotation.Inverse() * LowerRotation);
  BoneSpaceTransforms[B].ScaleTranslation(Stretch);
  BoneSpaceTransforms[C].ScaleTranslation(Stretch);
  if (!bArm)
  {
    BoneSpaceTransforms[C].SetRotation(LowerRotation.Inverse() * Reference[C].GetRotation());
  }
}

void UVRMannequin::UpdateSentry(float Time, float Pain, bool bCasting, bool bRunning)
{
  if (!GetSkinnedAsset()) return;
  const FReferenceSkeleton& Skeleton = GetSkinnedAsset()->GetRefSkeleton();
  const auto& Pose = Skeleton.GetRefBonePose();
  if (BoneSpaceTransforms.Num() != Pose.Num()) return;
  BoneSpaceTransforms = Pose;
  if (Reference.IsEmpty())
  {
    Reference = Pose;
    for (int32 I = 1; I < Pose.Num(); ++I)
    {
      Reference[I] *= Reference[Skeleton.GetParentIndex(I)];
    }
  }
  const float Twist = FMath::Sin(Time * 13.f);
  const float Flinch = FMath::Sin(Time * 19.f + .7f);
  const float Breath = FMath::Sin(Time * 3.f);
  const float Drop = Pain * (6.f + Flinch * 4.f);
  BoneSpaceTransforms[GetBoneIndex(TEXT("pelvis"))].AddToTranslation(FVector(0,0,-Drop));
  for (bool bLeft : {true,false})
  {
    const double Side = bLeft ? 1. : -1.;
    FVector Hand(Side * 26., 17., 97. + Breath * 2.);
    const double RunStep = bRunning ? Side*FMath::Sin(Time*15.f) : 0.;
    if (bRunning) Hand = FVector(Side*24.,24.-RunStep*29.,118.-RunStep*10.);
    if (bCasting && !bLeft) Hand = FVector(-17, 62, 141);
    const FVector Recoil(Side * (31. + Twist * 16.), 24. + Side * Flinch * 12.,
                         138. + Side * 28. * FMath::Sin(Time * 16.f));
    SolveLimb(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"),
              bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"),
              bLeft ? TEXT("hand_l") : TEXT("hand_r"), FMath::Lerp(Hand, Recoil, Pain),
              FVector(Side * .9,-.65,-1),true);
    SolveLimb(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"),
              bLeft ? TEXT("calf_l") : TEXT("calf_r"),
              bLeft ? TEXT("foot_l") : TEXT("foot_r"), FVector(Side*17, Side*10+RunStep*35., 8.25+FMath::Max(0.,RunStep)*21.),
              FVector(Side*.15,1,0),false);
  }
  // Rotate the entire upper chain about the waist after solving the limbs.
  const int32 Spine = GetBoneIndex(TEXT("spine_01"));
  const FQuat Parent = Reference[Skeleton.GetParentIndex(Spine)].GetRotation();
  const FQuat Bend = FRotator(Pain*Twist*13., Pain*Flinch*22., Breath*1.5 + Pain*(9.+17.*Twist)).Quaternion();
  BoneSpaceTransforms[Spine].SetRotation(Parent.Inverse()*Bend*Reference[Spine].GetRotation());
  MarkRefreshTransformDirty();
  RefreshBoneTransforms();
}

void UVRMannequin::UpdateBody(const FTransform& View, const TOptional<FVector>& Left,
                              const TOptional<FVector>& Right, float DeltaSeconds)
{
  const FReferenceSkeleton& Skeleton = GetSkinnedAsset()->GetRefSkeleton();
  const auto& Pose = Skeleton.GetRefBonePose();
  if (BoneSpaceTransforms.Num() != Pose.Num())
  {
    return;
  }
  BoneSpaceTransforms = Pose;
  const FVector Eye = View.GetLocation();
  const float Yaw = View.Rotator().Yaw;
  if (!bInitialized)
  {
    Reference = Pose;
    for (int32 Index = 1; Index < Pose.Num(); ++Index)
    {
      Reference[Index] *= Reference[Skeleton.GetParentIndex(Index)];
    }
    Heading = Yaw;
    PreviousEye = Eye;
    bInitialized = true;
  }

  // A small head turn should not swivel the whole torso.
  const float Turn = FMath::FindDeltaAngleDegrees(Heading, Yaw);
  Heading += FMath::Clamp(Turn - FMath::Clamp(Turn, -18.f, 18.f),
                          -220.f * DeltaSeconds, 220.f * DeltaSeconds);
  const FVector Forward = FRotator(0, Heading, 0).Vector();
  FHitResult Floor;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(VRBodyFloor), false, GetOwner());
  const bool bGrounded = GetWorld()->LineTraceSingleByChannel(Floor, Eye,
      Eye - FVector::UpVector * 300, ECC_Visibility, Query) && Floor.ImpactNormal.Z > 0.65;
  const double Height = bGrounded ? Eye.Z - Floor.ImpactPoint.Z : StandingHeight;
  if (Height > 145 && Height < 201)
  {
    StandingHeight = FMath::FInterpTo(StandingHeight, FMath::Max(StandingHeight, float(Height)), DeltaSeconds, 3.f);
  }
  const float Scale = StandingHeight / 168.f;
  const double Drop = FMath::Clamp(168.0 - Height / Scale, 0.0, 75.0);
  const FVector Base = Eye - Forward * (13.0 + Drop * 0.25) * Scale - FVector::UpVector * Height;
  SetWorldTransform(FTransform(FRotator(0, Heading - 90, 0), Base, FVector(Scale)));
  BoneSpaceTransforms[GetBoneIndex(TEXT("pelvis"))].AddToTranslation(FVector(0, 0, -Drop));
  for (FName Bone : {FName("neck_01"), FName("hand_l"), FName("hand_r")})
  {
    BoneSpaceTransforms[GetBoneIndex(Bone)].SetScale3D(FVector::ZeroVector);
  }

  const double Travel = FVector::Dist2D(Eye, PreviousEye);
  PreviousEye = Eye;
  Stride = FMath::FInterpTo(Stride, FMath::Clamp(float(Travel / FMath::Max(DeltaSeconds, 0.001f)), 0.f, 95.f), DeltaSeconds, 10.f);
  Phase = FMath::Fmod(Phase + float(Travel) * 0.064f, 2.f * PI);
  for (bool bLeft : {true, false})
  {
    const double Side = bLeft ? 1 : -1;
    const auto& Wrist = bLeft ? Left : Right;
    const FVector Target = Wrist.IsSet() ? GetComponentTransform().InverseTransformPosition(Wrist.GetValue())
                                         : FVector(Side * 24, 13, 94 - Drop);
    SolveLimb(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"),
              bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"),
              bLeft ? TEXT("hand_l") : TEXT("hand_r"), Target, FVector(Side * 0.65, -0.55, -1), true);
    const FVector Foot(Side * 14, 4 + Side * FMath::Sin(Phase) * Stride * 0.16,
                       8.25 + FMath::Max(0.0, Side * FMath::Cos(Phase)) * Stride * 0.075);
    SolveLimb(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"), bLeft ? TEXT("calf_l") : TEXT("calf_r"),
              bLeft ? TEXT("foot_l") : TEXT("foot_r"), Foot, FVector(Side * 0.15, 1, 0), false);
  }
  MarkRefreshTransformDirty();
  RefreshBoneTransforms();
}
