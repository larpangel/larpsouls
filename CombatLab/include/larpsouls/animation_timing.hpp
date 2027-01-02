#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::combat::animation {
inline double speed(double overrideRate,double normalSeconds){
    if(std::isfinite(overrideRate)&&overrideRate>0.)return std::clamp(overrideRate,.35,1.5);
    if(!std::isfinite(normalSeconds))normalSeconds=1.2;
    return .60/std::clamp(normalSeconds,.7,1.65);
}
// Closed-form response: subdividing the same elapsed time gives the same blend.
inline double smooth_alpha(double dt,double response){
    if(!std::isfinite(dt)||!std::isfinite(response)||dt<=0.||response<=0.)return 0.;
    return -std::expm1(-dt*response);
}
// Only refine short intervals if measured world motion warrants it.
inline bool refine_interval(double phase,double angle,double travel){
    return std::isfinite(phase)&&std::isfinite(angle)&&std::isfinite(travel)&&
        phase>.002&&phase<=.125&&(phase>.018||angle>=.25||travel>=12.);
}
inline bool trace_due(int mode,double now,double previous){
    if(mode<=0||!std::isfinite(now))return false;
    return mode>=2||!std::isfinite(previous)||now<previous||now-previous>=1./30.-1e-8;
}
}
