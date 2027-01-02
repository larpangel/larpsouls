#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::combat::knockback {
struct XY {double x=0.,y=0.;};
inline XY unit(XY v) {
    const double l=std::hypot(v.x,v.y);
    return std::isfinite(l)&&l>1e-6?XY{v.x/l,v.y/l}:XY{};
}
inline XY melee(XY outward,XY tangent) {
    outward=unit(outward);tangent=unit(tangent);
    // Keep laterality of the animated/contact tangent but don't pull an enemy
    // back toward the attacker. A stationary or vertical cut pushes outward.
    const double dot=outward.x*tangent.x+outward.y*tangent.y;
    if(dot<0.)tangent={tangent.x-dot*outward.x,tangent.y-dot*outward.y};
    tangent=unit(tangent);
    return unit({.40*outward.x+.60*tangent.x,.40*outward.y+.60*tangent.y});
}
inline double distance(double cm) {return std::isfinite(cm)?std::clamp(cm,0.,200.):0.;}
inline constexpr double duration=.18;
}
