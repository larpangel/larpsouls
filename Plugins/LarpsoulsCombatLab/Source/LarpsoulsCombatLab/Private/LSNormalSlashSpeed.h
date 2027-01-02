#pragma once
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "larpsouls/clash_timing.hpp"
#include "larpsouls/animation_timing.hpp"
#include "LarpsoulsOptions.h"
// Experimental playtest only. Snapshot the speed when a montage starts;
// normalized hit windows remain tied to the authored clip phase.
inline TAutoConsoleVariable<float> GLSNormalSlashSpeed(
    TEXT("ls.SlashSpeed"), 0.f,
    TEXT("0 uses Settings duration; positive overrides. 1 restores original animation rate; 0.35-1.5 range."));
inline float LSNormalSlashSpeed()
{
    const float Rate=GLSNormalSlashSpeed.GetValueOnGameThread();
    return float(larpsouls::combat::animation::speed(Rate,ULSOptionsLibrary::LoadOptions().ExperimentalSlashSeconds));
}

inline TAutoConsoleVariable<int32> GLSClashLeadMs(
    TEXT("ls.ClashLeadMs"), 250,
    TEXT("Steel-only lead before each committed damage window, 0 restores strict window. 0-250ms."));
inline double LSClashOpen(double Open,double Duration)
{
    return larpsouls::combat::clash_open(Open,Duration,GLSClashLeadMs.GetValueOnGameThread());
}

inline TAutoConsoleVariable<int32> GLSRetimeNormal(TEXT("ls.RetimeNormalSlashes"),1,
    TEXT("1 allocates more of the authored normal-swing clock to visible active slash; 0 original pace."));
inline larpsouls::combat::animation::PhaseClock LSPhaseClock(bool enabled,double Open,double Close)
{return enabled&&GLSRetimeNormal.GetValueOnGameThread()!=0?larpsouls::combat::animation::PhaseClock{Open,Close}:larpsouls::combat::animation::PhaseClock{};}
