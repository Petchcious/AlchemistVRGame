#pragma once

#include "CoreMinimal.h"

// Physical signs and their results are intentionally separate.
enum class EAlchemyPose : uint8 { None, Create, Attack, Break, Point, Prison };
enum class EAlchemyRecipe : uint8 { None, GreatWall, CounterWall, StoneWave, StonePrison, Earthquake, StoneForest };

struct FAlchemyRecipe
{
  EAlchemyPose A, B;
  EAlchemyRecipe Spell;
  const TCHAR* Name;
  FLinearColor Color;
  bool bFloorOnly;

  static const FAlchemyRecipe* Resolve(EAlchemyPose Left, EAlchemyPose Right)
  {
    using P=EAlchemyPose;
    using R=EAlchemyRecipe;
    static const FAlchemyRecipe Recipes[] = {
      {P::Create,P::Create,R::GreatWall,   TEXT("GREAT WALL"),   {1.f,.61f,.045f},true},
      {P::Create,P::Break, R::CounterWall, TEXT("COUNTER WALL"), {.025f,.64f,1.f},false},
      {P::Create,P::Attack,R::StoneWave,   TEXT("STONE WAVE"),   {.56f,.045f,1.f},false},
      {P::Create,P::Prison,R::StonePrison, TEXT("STONE PRISON"), {.025f,1.f,.29f},true},
      {P::Break, P::Break, R::Earthquake,  TEXT("EARTHQUAKE"),   {1.f,.105f,.02f},true},
      {P::Attack,P::Attack,R::StoneForest, TEXT("STONE FOREST"), {1.f,.055f,.54f},true}
    };
    for (const auto& Recipe : Recipes)
      if ((Left==Recipe.A && Right==Recipe.B) || (Right==Recipe.A && Left==Recipe.B)) return &Recipe;
    return nullptr;
  }
};

// One hand's sign as the player means it. Fingers pass through other signs on
// their way and tracking drops frames, so a new sign has to be held first.
struct FSteadySign
{
  static constexpr float Settle = .15f, Forget = .3f;
  EAlchemyPose Pose = EAlchemyPose::None;
  EAlchemyPose Next = EAlchemyPose::None;
  float Age = 0.f, Blank = 0.f;

  void Update(EAlchemyPose Seen, bool Tracked, float Dt)
  {
    if (!Tracked || Seen==EAlchemyPose::None || Seen==EAlchemyPose::Point)
    {
      if ((Blank+=Dt)>Forget) *this={};
      return;
    }
    Blank=0.f;
    if (Seen!=Next) { Next=Seen; Age=0.f; }
    if ((Age+=Dt)>=Settle) Pose=Seen;
  }
};

struct FAlchemyCombination
{
  // Seconds a settled pair is held: from nothing, replacing another recipe, and
  // for two open palms, which is how every clap ends.
  static constexpr float First = .15f, Change = .3f, Palms = .45f;
  const FAlchemyRecipe* Preview = nullptr;
  const FAlchemyRecipe* Candidate = nullptr;
  float Age = 0.f, Missing = 0.f, Grace = 0.f;
  bool bReaching = false;

  // A stationary sign change replaces the recipe. A moving hand can close
  // to strike without changing the spell just before impact.
  void Update(const FAlchemyRecipe* Pair, bool Both, bool Reaching, float Dt, float Hold = 1.f)
  {
    if (!Both)
    {
      Candidate=nullptr;
      Age=0.f;
      Missing+=Dt;
      Grace+=Dt;
      if (Missing>.25f || Grace>.4f) Preview=nullptr;
      return;
    }
    Missing=0.f;
    if (Preview && Pair==Preview)
    {
      Candidate=Pair;
      Age=Grace=0.f;
      bReaching=false;
      return;
    }
    if (Preview)
    {
      if (Grace==0.f) bReaching=Reaching;
      Grace+=Dt;
      if (Grace>.4f) bReaching=false;
      if (bReaching) return;
      // The old rings stay up until the new pair is certain.
      if (!Pair && Grace>.4f) Preview=nullptr;
    }
    if (Candidate!=Pair) { Candidate=Pair; Age=0.f; }
    if (!Pair) return;
    const float Need=Pair->Spell==EAlchemyRecipe::GreatWall ? Palms : Preview ? Change : First;
    if ((Age+=Dt)>=Need*Hold)
    {
      Preview=Pair;
      Age=Grace=0.f;
      bReaching=false;
    }
  }
};
