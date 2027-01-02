#pragma once
#include "HAL/IConsoleManager.h"
#include "larpsouls/steel_assist.hpp"
inline TAutoConsoleVariable<int32> GLSSteelAI(TEXT("ls.SteelAI"),1,
    TEXT("1 scores predicted guard intervals, stabilizes clash IK and rebounds clean blocks. 0 restores experiment 1."));
inline TAutoConsoleVariable<int32> GLSAdaptiveGuard(TEXT("ls.AdaptiveGuard"),1,
    TEXT("1 enables predicted guard pose, confirmed steel parry/bind and body-block fallback; 0 restores prior defense."));

inline TAutoConsoleVariable<int32> GLSGuardPoseResponsive(TEXT("ls.GuardPoseResponsive"),1,
    TEXT("1 wider, faster virtual guard pose; 0 original adaptive guard presentation."));

inline TAutoConsoleVariable<int32> GLSPredictOpeningSlash(TEXT("ls.PredictOpeningSlash"),1,
    TEXT("1 match the nearest committed A/B animation for new combo openers; 0 always open A."));

inline TAutoConsoleVariable<float> GLSSteelAssistRadius(TEXT("ls.SteelAssistRadius"),5.f,
    TEXT("Game-only blade contact proxy radius on tapered misses, 0 strict; capped at 8 virtual cm."));
inline TAutoConsoleVariable<int32> GLSClashForecastMs(TEXT("ls.ClashForecastMs"),250,
    TEXT("Authored animation forecast horizon in game milliseconds, 100-350; not a hit authority."));

inline TAutoConsoleVariable<float> GLSGuardAssistRadius(TEXT("ls.GuardAssistRadius"),8.f,
    TEXT("Measured virtual guard contact margin, 0 strict to 8 units."));
inline TAutoConsoleVariable<int32> GLSClashChoreo(TEXT("ls.ClashChoreo"),1,
    TEXT("1 enables a small single planned authored-swing animation offset for mutual near-clashes."));
inline TAutoConsoleVariable<int32> GLSGuardPlanLatch(TEXT("ls.GuardPlanLatch"),1,
    TEXT("1 holds one component-space guard target per incoming action; 0 follows every prediction."));
