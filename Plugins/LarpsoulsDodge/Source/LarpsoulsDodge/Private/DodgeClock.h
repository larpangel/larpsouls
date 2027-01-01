#pragma once

#include <cmath>

// Times are absolute seconds on the same gameplay clock. Reset when changing worlds.
struct FDodgeClock
{
    bool TryStart(double Now, double Duration, double Recovery)
    {
        if (!std::isfinite(Now) || !std::isfinite(Duration) || !std::isfinite(Recovery)
            || Now < ReadyAt || Duration <= 0.0 || Recovery < 0.0)
        {
            return false;
        }

        const double End = Now + Duration;
        const double Ready = End + Recovery;
        // Reject overflow and intervals too short to advance this clock.
        if (!std::isfinite(Ready) || End <= Now || (Recovery > 0.0 && Ready <= End))
        {
            return false;
        }

        StartedAt = Now;
        ActiveUntil = End;
        ReadyAt = Ready;
        return true;
    }

    bool IsActive(double Now) const
    {
        return StartedAt <= Now && Now < ActiveUntil;
    }

    bool IsRecovering(double Now) const
    {
        return ActiveUntil <= Now && Now < ReadyAt;
    }

    void Reset()
    {
        StartedAt = ActiveUntil = ReadyAt = 0.0;
    }

private:
    double StartedAt = 0.0;
    double ActiveUntil = 0.0;
    double ReadyAt = 0.0;
};
