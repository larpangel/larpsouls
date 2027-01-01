#pragma once
#include <cmath>
#include <optional>

namespace larpsouls::settings {
constexpr double CsReferenceYaw = 0.022;
constexpr double CentimetresPerInch = 2.54;

struct MouseProfile {
    double sensitivity = 1.0;
    double cs_dpi = 800.0;
    double unreal_dpi = 800.0;
    double cs_yaw = CsReferenceYaw;
    double cs_pitch = CsReferenceYaw;
    bool invert_pitch = false;
};
struct Calibration {
    // Absolute measured rotation at multiplier 1, degrees per count.
    double yaw_deg_per_count = 1.0;
    double pitch_deg_per_count = 1.0;
};
struct Match {
    double edpi;
    double cm_per_turn;
    double yaw_deg_per_count;
    double pitch_deg_per_count;
};
struct Multipliers { double yaw; double pitch; };
inline bool in_range(double n,double lo,double hi) noexcept {
    return std::isfinite(n) && n>=lo && n<=hi;
}
inline bool valid(const MouseProfile& m) noexcept {
    return in_range(m.sensitivity,0.01,25.0) &&
           in_range(m.cs_dpi,100.0,32000.0) &&
           in_range(m.unreal_dpi,100.0,32000.0) &&
           in_range(m.cs_yaw,0.001,0.1) &&
           in_range(m.cs_pitch,0.001,0.1);
}
inline std::optional<Match> match(const MouseProfile& m) noexcept {
    if(!valid(m))return std::nullopt;
    const double ratio=m.cs_dpi/m.unreal_dpi;
    return Match {
        m.sensitivity*m.cs_dpi,
        (360.0*CentimetresPerInch)/(m.sensitivity*m.cs_yaw*m.cs_dpi),
        m.sensitivity*m.cs_yaw*ratio,
        m.sensitivity*m.cs_pitch*ratio
    };
}
inline std::optional<Multipliers> multiplier(const MouseProfile& m,const Calibration& c) noexcept {
    const auto target=match(m);
    if(!target || !in_range(c.yaw_deg_per_count,0.00001,100.0) ||
       !in_range(c.pitch_deg_per_count,0.00001,100.0))return std::nullopt;
    return Multipliers{target->yaw_deg_per_count/c.yaw_deg_per_count,
                       target->pitch_deg_per_count/c.pitch_deg_per_count*(m.invert_pitch?-1.0:1.0)};
}
// Positive rotation magnitudes. The adapter normalizes platform input signs
// once, then applies the optional invert switch. No delta-time multiplier.
inline std::optional<Multipliers> raw_rotation(const MouseProfile& m,double x_counts,double y_counts) noexcept {
    const auto target=match(m);
    if(!target || !std::isfinite(x_counts)||!std::isfinite(y_counts))return std::nullopt;
    const Multipliers result{x_counts*target->yaw_deg_per_count,
      y_counts*target->pitch_deg_per_count*(m.invert_pitch?-1.0:1.0)};
    if(!std::isfinite(result.yaw)||!std::isfinite(result.pitch))return std::nullopt;
    return result;
}
} // namespace larpsouls::settings
