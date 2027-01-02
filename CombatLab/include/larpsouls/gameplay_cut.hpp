#pragma once
#include "contact_geometry.hpp"

namespace larpsouls::combat::gameplay_cut {
enum class Grade { Unmeasured, Graze, Clean, Deep };
struct Result { Grade grade=Grade::Unmeasured; double multiplier=1.,coverage=0.; };
// Arcade classification of an already validated game-character hit.
// Samples the overlap of the accepted virtual blade segment with the
// character's collision capsule plus a small visual-engagement band.
// No new hits are created; no anatomical or physical injury model.
inline Result rate(const contact::Rod& blade,const contact::Rod& target) {
    using namespace contact;
    const V d=blade.tip-blade.base;
    const double length=d.length();
    if(!blade.valid()||!target.valid()||!std::isfinite(length)||length<1e-6)return {};
    // Convex capsule: the near region is one interval containing the closest station.
    const double radius=blade.radius+target.radius+3.;
    auto inside=[&](double u){
        const V p=blade.base+d*u;
        const V q=segments(p,p,target.base,target.tip).b;
        const V e=p-q;
        return e.dot(e)<=radius*radius;
    };
    const auto nearest=segments(blade.base,blade.tip,target.base,target.tip);
    if(!inside(nearest.u))return {Grade::Graze,.25,0.};
    auto boundary=[&](double end){
        if(inside(end))return end;
        double inner=nearest.u;
        for(int i=0;i<22;++i){const double mid=(inner+end)*.5;if(inside(mid))inner=mid;else end=mid;}
        return inner;
    };
    const double fraction=std::clamp(boundary(1.)-boundary(0.),0.,1.);
    const double q=std::clamp(fraction/.35,0.,1.);
    const double mult=.25+.75*q*q*(3.-2.*q);
    return {mult<.45?Grade::Graze:mult<.85?Grade::Clean:Grade::Deep,mult,fraction};
}
}
