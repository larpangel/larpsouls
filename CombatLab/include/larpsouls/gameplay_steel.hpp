#pragma once
#include "tapered_steel.hpp"
namespace larpsouls::contact {
// Measured game contact only: closing initial overlap at the sample boundary
// is an interception, while resting/separating overlap never earns one.
inline Hit closingContact(Hit h){
    if((h.status!=Status::Impact&&h.status!=Status::Overlap)||!std::isfinite(h.closing)||
       h.closing<=0.||!h.normal.finite()||h.normal.length()<.99){h.status=Status::Miss;return h;}
    h.status=Status::Impact;return h;
}
struct GameplaySteelHit {Hit hit{};bool assisted=false;Status rawStatus=Status::Miss;};
// Timed game-only virtual guard volume. Uses measured current-frame geometry,
// not the forecast. An overlapping incoming animated blade qualifies even
// when the signed normal is not closing. Static or invalid samples do not.
inline Hit parryVolume(Rod guard,Rod incoming,Query q,double radius){
    if(!std::isfinite(radius)||radius<=guard.radius||radius>120.||
       incoming.m.travel.length()+std::abs(incoming.m.turn)*incoming.extent()<1e-6)return {};
    guard.radius=radius;
    auto h=sweep(guard,incoming,q);
    if(h.status!=Status::Impact&&h.status!=Status::Overlap)return {};
    const auto near=nearest(guard,incoming,h.time);
    h.point=near.b; // audible/visible response at measured opposing blade, not giant volume surface
    if(!h.point.finite()||!h.normal.finite()||h.normal.length()<.99)return {};
    h.status=Status::Impact;
    return h;
}
inline GameplaySteelHit gameplaySteel(const EdgeBlade& a,const EdgeBlade& b,Query q,bool taperedProfile,double assistRadius){
    const auto raw=taperedProfile?edgeSweep(a,b,q):sweep(a.rod,b.rod,q);
    auto exact=closingContact(raw);
    if(exact.status==Status::Impact)return {exact,false,raw.status};
    // A declared modest virtual collision margin is only queried for an
    // actual measured sweep, never for hypothetical future contact.
    if(raw.status!=Status::Miss||!std::isfinite(assistRadius)||assistRadius<=0.)return {exact,false,raw.status};
    Rod ra=a.rod,rb=b.rod;
    ra.radius=std::max(ra.radius,std::min(8.,assistRadius));
    rb.radius=std::max(rb.radius,std::min(8.,assistRadius));
    auto extra=closingContact(sweep(ra,rb,q));
    return {extra,extra.status==Status::Impact,raw.status};
}
}
