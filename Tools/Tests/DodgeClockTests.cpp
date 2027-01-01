// Standalone C++17 regression tests. No Unreal headers or runtime required.
#include "../../Plugins/LarpsoulsDodge/Source/LarpsoulsDodge/Private/DodgeClock.h"

#include <cmath>
#include <cstdio>
#include <limits>

int main()
{
    int Checks = 0;
    int Failures = 0;
    auto Expect = [&](bool Passed, const char* Reason)
    {
        ++Checks;
        if (!Passed)
        {
            ++Failures;
            std::fprintf(stderr, "FAIL: %s\n", Reason);
        }
    };

    FDodgeClock Clock;
    Expect(!Clock.IsActive(0) && !Clock.IsRecovering(0), "idle at spawn");
    Expect(Clock.TryStart(2, 0.25, 0.5), "first dodge");
    Expect(!Clock.IsActive(1) && !Clock.IsRecovering(1), "before start");
    Expect(!Clock.TryStart(1, 1, 1), "reject clock rewind");
    Expect(Clock.IsActive(2) && !Clock.IsRecovering(2), "active at start");
    Expect(!Clock.TryStart(2, 1, 1), "reject duplicate input");
    Expect(!Clock.TryStart(2.125, 1, 1), "reject input during dodge");
    Expect(Clock.IsActive(std::nextafter(2.25, 2.0)), "active until last instant");
    Expect(!Clock.IsActive(2.25) && Clock.IsRecovering(2.25), "recovery begins at end");
    Expect(!Clock.TryStart(2.25, 1, 1), "cannot cancel recovery");
    const double LastRecovery = std::nextafter(2.75, 2.0);
    Expect(Clock.IsRecovering(LastRecovery), "last recovery instant");
    Expect(!Clock.TryStart(LastRecovery, 1, 1), "reject early retry");
    Expect(!Clock.IsActive(2.75) && !Clock.IsRecovering(2.75), "no buffered dodge");
    Expect(Clock.TryStart(2.75, 0.25, 0), "retry exactly when ready");
    Expect(!Clock.IsRecovering(3) && Clock.TryStart(3, 1, 1), "zero recovery");
    Clock.Reset();
    Expect(!Clock.IsActive(3) && !Clock.IsRecovering(4), "reset clears both windows");
    Expect(Clock.TryStart(0, 1, 1), "reset permits a fresh world clock");
    Expect(Clock.TryStart(60, 1, 1), "no tick needed to expire a dodge");

    const auto Reject = [&](double Now, double Duration, double Recovery, const char* Reason)
    {
        FDodgeClock Fresh;
        Expect(!Fresh.TryStart(Now, Duration, Recovery), Reason);
        Expect(Fresh.TryStart(0, 1, 1), "invalid input leaves clock usable");
    };
    const double Inf = std::numeric_limits<double>::infinity();
    const double NaN = std::numeric_limits<double>::quiet_NaN();
    const double Max = std::numeric_limits<double>::max();
    Reject(-1, 1, 1, "negative start");
    Reject(1, 0, 1, "zero duration");
    Reject(1, -1, 1, "negative duration");
    Reject(1, 1, -1, "negative recovery");
    Reject(NaN, 1, 1, "NaN start");
    Reject(1, NaN, 1, "NaN duration");
    Reject(1, 1, NaN, "NaN recovery");
    Reject(Inf, 1, 1, "infinite start");
    Reject(1, Inf, 1, "infinite duration");
    Reject(1, 1, Inf, "infinite recovery");
    Reject(Max, Max, 0, "active end overflow");
    Reject(0, Max, Max, "recovery end overflow");
    Reject(1, 1e-20, 0, "duration lost to rounding");
    Reject(0, 1, 1e-20, "recovery lost to rounding");

    std::printf("DodgeClock: %d/%d checks passed\n", Checks - Failures, Checks);
    return Failures == 0 ? 0 : 1;
}
