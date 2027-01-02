#pragma once
#include "HAL/IConsoleManager.h"
#include "larpsouls/adaptive_guard.hpp"
inline TAutoConsoleVariable<int32> GLSAdaptiveGuard(TEXT("ls.AdaptiveGuard"),1,
    TEXT("1 enables predicted guard pose, confirmed steel parry/bind and body-block fallback; 0 restores prior defense."));
