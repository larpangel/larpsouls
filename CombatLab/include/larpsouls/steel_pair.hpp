#pragma once
#include "contact_response.hpp"

namespace larpsouls::contact {
// Two committed cuts. Any non-Rest result invalidates BOTH original paths.
// These are bounded hand targets, never impulses applied to character roots.
// Withdraw A along hit.normal, B opposite. Slip is in world cm, hold in seconds.
struct SteelPair {
    Hit hit{};
    Result result=Result::Rest;
    double hold=0,retreatA=0,retreatB=0;
    V slipA{},slipB{};
};

inline SteelPair respond(const Rod& a,const Rod& b,Query q,const Hit& contactHit){
    SteelPair out;
    out.hit=contactHit;
    const Hit& h=out.hit;
    if(h.status!=Status::Impact||!(h.closing>0)||!std::isfinite(h.closing)||
       !std::isfinite(h.sliding)||h.normal.length()<.99)return out;
    const Tuning t{};
    const V n=h.normal;
    const V axisA=rotate(a.tip-a.base,a.m.axis,a.m.turn*h.time).unit();
    const V axisB=rotate(b.tip-b.base,b.m.axis,b.m.turn*h.time).unit();

    // Equal nominal masses. Inverse effective mass in the normal direction
    // is 1/m + |r x n|^2 / I. Approximate I/m by the squared radius of
    // gyration of a uniform blade about the grip plus wrist support.
    auto mobility=[&](const Rod& rod){
        const V base=rod.base-rod.m.pivot,tip=rod.tip-rod.m.pivot;
        const double gyration2=(base.dot(base)+base.dot(tip)+tip.dot(tip))/3.+225.;
        const V lever=(h.point-rod.m.center(h.time)).cross(n);
        return 1.+lever.dot(lever)/gyration2;
    };
    const double ma=mobility(a),mb=mobility(b);
    const double shareA=ma/(ma+mb),shareB=mb/(ma+mb);
    if(!std::isfinite(shareA)||!std::isfinite(shareB))return out;

    if(h.closing<t.minimumClosing)out.result=Result::Arrest;
    else if(h.sliding>t.glanceRatio*h.closing)out.result=Result::Glance;
    else if(std::max(ma,mb)>std::min(ma,mb)*t.advantage)out.result=Result::Displaced;
    else if(h.closing<t.bindSpeed&&h.sliding<.5*h.closing&&axisA.cross(axisB).length()>.5){
        // Balanced crossed steel can stay at contact briefly. A bind has
        // no separating kick or slide during its hold.
        out.result=Result::Bind;
        out.hold=t.bindSeconds;
        return out;
    }else out.result=Result::Rebound;

    // Dissipate motion in a short, fixed response window, independent of
    // render dt. Clamp total separation before dividing it between arms.
    const bool glance=out.result==Result::Glance;
    out.hold=glance?.035:out.result==Result::Arrest?.055:.065;
    const double separation=std::min(12.,h.closing*(glance?.002:.007));
    out.retreatA=separation*shareA;
    out.retreatB=separation*shareB;

    // Preserve tangential slip after a friction impulse proportional to
    // closing speed. Use the same blade stations as the contact query.
    const V pa=a.m.at(a.base+(a.tip-a.base)*h.alongA,h.time);
    const V pb=b.m.at(b.base+(b.tip-b.base)*h.alongB,h.time);
    const V relative=(a.m.velocity(pa,h.time)-b.m.velocity(pb,h.time))*(1./q.seconds);
    const V tangent=relative-n*relative.dot(n);
    const double slip=std::min(6.,std::max(0.,h.sliding-.32*h.closing)*(glance?.012:.004));
    out.slipA=tangent.unit()*(slip*shareA);
    out.slipB=tangent.unit()*(-slip*shareB);
    return out;
}
inline SteelPair clash(const Rod& a,const Rod& b,Query q){
    return respond(a,b,q,sweep(a,b,q));
}
} // namespace larpsouls::contact
