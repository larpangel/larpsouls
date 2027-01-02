#pragma once
#include <algorithm>
#include <cmath>
#include <optional>

namespace larpsouls::combat::blade {

// A frame is a pair of monotonic pose timestamps, not a discrete "is active"
// flag. Only the portion overlapping the authored active window is sampled.
struct Span { double begin, end; }; // fractions of the frame, [0,1]
inline std::optional<Span> clip(double previous, double current,
                                double open, double close) noexcept {
    if (!std::isfinite(previous) || !std::isfinite(current) ||
        !std::isfinite(open) || !std::isfinite(close) ||
        previous < 0 || current > 1 || current <= previous ||
        open < 0 || close > 1 || open >= close) return std::nullopt;
    const double a = std::max(previous, open);
    const double b = std::min(current, close);
    if (b <= a) return std::nullopt;
    const double d = current - previous;
    return Span{(a - previous) / d, (b - previous) / d};
}

// Bound the distance moved by ANY point of a rigid blade interpolated
// between two sampled poses, including translation, rotation, and scale.
// Steps sample a continuous capsule down the blade at each temporal slice.
// Half-radius spacing limits between-slice misses without inflating damage.
inline constexpr int max_steps = 96;
inline int subdivisions(double travel_bound_cm, double radius_cm) noexcept {
    if (!std::isfinite(travel_bound_cm) || !std::isfinite(radius_cm) ||
        travel_bound_cm < 0 || radius_cm <= 0) return 0;
    const double needed = std::ceil(travel_bound_cm / (radius_cm * .5));
    if (!std::isfinite(needed) || needed > max_steps) return 0;
    return std::max(1, static_cast<int>(needed));
}

inline bool continuous(double elapsed_seconds, double actor_translation_cm,
                       double angular_radians) noexcept {
    // A teleport/seek/hitch must not fabricate a giant damaging sweep.
    return std::isfinite(elapsed_seconds) && elapsed_seconds > 0 &&
        elapsed_seconds <= .125 &&
        std::isfinite(actor_translation_cm) && actor_translation_cm >= 0 &&
        actor_translation_cm <= 150 &&
        std::isfinite(angular_radians) && angular_radians >= 0 &&
        angular_radians <= 2.09439510239319549; // 120 degrees
}

} // namespace larpsouls::combat::blade
