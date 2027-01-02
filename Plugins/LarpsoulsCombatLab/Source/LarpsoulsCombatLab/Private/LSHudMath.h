#pragma once
#include <algorithm>
#include <cmath>

namespace ls_hud
{
inline float ratio(double value, double capacity)
{
    if (!std::isfinite(value) || !std::isfinite(capacity) || capacity <= 0) return -1;
    return static_cast<float>(std::clamp(value / capacity, 0., 1.));
}

inline float follow(float previous, float target, float dt, float rate)
{
    if (previous < 0 || target <= 0 || rate <= 0) return target;
    const float remaining = (previous - target) * std::exp(-rate * std::max(dt, 0.f));
    return std::abs(remaining) < .001f ? target : target + remaining;
}

// Right edge at normalized depth y. The lower shelf joins the tip with a bevel.
inline float edge(float y, float width, float height)
{
    return y < .64f ? width - y * height * .65f
                    : width * .57f - (y - .64f) * height * .75f;
}
inline bool relevant(float distance, float range, float nearRange, bool focused, bool hurt)
{
    return distance <= range && (focused || hurt || distance <= nearRange);
}
}
