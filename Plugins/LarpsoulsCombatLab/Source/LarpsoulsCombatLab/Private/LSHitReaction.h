#pragma once
#include "CoreMinimal.h"
#include "larpsouls/hit_reaction.hpp"
class ACharacter;
class UWorld;

// Tracks current stock HP and only shortens an observed nonfatal partial
// skeletal ragdoll. Never changes actor movement, input, or montage state.
class FLSHitReactionTracker
{
public:
    void Update(UWorld* World,double Now,int32 Milliseconds);
    void BeginParry(ACharacter* Enemy,double Now,int32 Milliseconds);
private:
    TMap<TWeakObjectPtr<ACharacter>,larpsouls::reaction::Recovery> Reactions;
};
