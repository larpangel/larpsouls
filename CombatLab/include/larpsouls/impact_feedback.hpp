#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::combat::impact {
struct Offset { double right_cm=0.,up_cm=0.,roll_deg=0.; };
inline Offset sample(double elapsed,double duration,double strength,bool skill) {
    if(!std::isfinite(elapsed)||!std::isfinite(duration)||!std::isfinite(strength)
        ||duration<.06||duration>.25||strength<=0.||elapsed<0.||elapsed>=duration)return {};
    const double t=elapsed/duration;
    const double envelope=std::min(1.,t*12.)*(1.-t)*(1.-t);
    const double w=std::clamp(strength,0.,2.)*(skill?1.2:1.)*envelope;
    // Camera-local translation and roll only: never modify controller aim.
    constexpr double pi=3.14159265358979323846;
    return {w*1.3*std::sin(t*4.4*pi),w*.8*std::sin(t*3.4*pi),w*.7*std::sin(t*4.4*pi)};
}
}
