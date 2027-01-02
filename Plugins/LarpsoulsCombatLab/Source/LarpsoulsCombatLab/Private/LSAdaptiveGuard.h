#pragma once
#include "HAL/IConsoleManager.h"
#include "larpsouls/adaptive_guard.hpp"
inline TAutoConsoleVariable<int32> GLSAdaptiveGuard(TEXT("ls.AdaptiveGuard"),1,
    TEXT("1 enables predicted guard pose, confirmed steel parry/bind and body-block fallback; 0 restores prior defense."));

inline TAutoConsoleVariable<int32> GLSGuardPoseResponsive(TEXT("ls.GuardPoseResponsive"),1,
    TEXT("1 wider, faster virtual guard pose; 0 original adaptive guard presentation."));

inline TAutoConsoleVariable<int32> GLSPredictOpeningSlash(TEXT("ls.PredictOpeningSlash"),1,
    TEXT("1 match the nearest committed A/B animation for new combo openers; 0 always open A."));
