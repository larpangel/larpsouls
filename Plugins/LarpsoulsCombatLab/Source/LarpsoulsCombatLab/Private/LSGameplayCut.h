#pragma once
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "larpsouls/gameplay_cut.hpp"

// Experimental gameplay-grade feedback, after the existing damage validator.
inline TAutoConsoleVariable<int32> GLSGameplayCutEnabled(TEXT("ls.CutDamageScale"),1,
    TEXT("1 grades confirmed melee character contacts, 0 restores original damage."));
inline larpsouls::combat::gameplay_cut::Result LSRateCut(AActor* Target,const FVector& Base,const FVector& Tip,float Radius)
{
    namespace c=larpsouls::contact;
    using larpsouls::combat::gameplay_cut::rate;
    auto* C=Cast<ACharacter>(Target);const auto* Capsule=C?C->GetCapsuleComponent():nullptr;
    if(!Capsule||!FMath::IsFinite(Radius)||Radius<=0.f)return {};
    auto V=[](const FVector& P){return c::V{P.X,P.Y,P.Z};};
    const FVector Center=Capsule->GetComponentLocation();
    const double R=Capsule->GetScaledCapsuleRadius();
    const FVector Axis=Capsule->GetUpVector()*FMath::Max(0.,Capsule->GetScaledCapsuleHalfHeight()-R);
    const c::Rod Blade{{V(Base),{}},V(Base),V(Tip),Radius},Body{{V(Center),{}},V(Center-Axis),V(Center+Axis),R};
    return rate(Blade,Body);
}
inline float LSCutMultiplier(const larpsouls::combat::gameplay_cut::Result& R)
{
    return GLSGameplayCutEnabled.GetValueOnGameThread()?float(R.multiplier):1.f;
}
inline const TCHAR* LSCutLabel(larpsouls::combat::gameplay_cut::Grade G)
{
    using larpsouls::combat::gameplay_cut::Grade;
    switch(G){case Grade::Graze:return TEXT("GRAZE");case Grade::Clean:return TEXT("CLEAN CUT");case Grade::Deep:return TEXT("DEEP CUT");default:return TEXT("");}
}
