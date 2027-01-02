#pragma once
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
// Experimental playtest only. Snapshot the speed when a montage starts;
// normalized hit windows remain tied to the authored clip phase.
inline TAutoConsoleVariable<float> GLSNormalSlashSpeed(
    TEXT("ls.SlashSpeed"), 0.65f,
    TEXT("Normal player slash and all armed enemy swing play rate. 1 restores original speed; range 0.35-1.5."));
inline float LSNormalSlashSpeed()
{
    const float Rate=GLSNormalSlashSpeed.GetValueOnGameThread();
    return FMath::IsFinite(Rate) ? FMath::Clamp(Rate,0.35f,1.5f) : 1.f;
}
