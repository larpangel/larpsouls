#pragma once
#include "contact_geometry.hpp"
#include "sword_defense.hpp"
namespace larpsouls::combat::adaptive_guard {
// Virtual mannequin guard presentation; never changes collision authority.
struct PoseTuning {
    double horizon, gap, shift, turn, follow, blend, raise;
    double shoulder, elbow, wrist, minReachDot;
};
inline constexpr PoseTuning pose_tuning(bool responsive){
    return responsive ? PoseTuning{.20,95.,44.,58.,34.,36.,30.,72.,82.,55.,-.12}
                      : PoseTuning{.14,65.,22.,20.,16.,14.,18.,42.,65.,32.,.1};
}
// Choose only a combo opener; subsequent normal animations alternate.
inline bool combo_continues(double elapsed,double previousDuration,double reset,bool adaptive){
    if(!std::isfinite(elapsed)||!std::isfinite(previousDuration)||!std::isfinite(reset)||elapsed<0.||previousDuration<0.||reset<0.)return false;
    return elapsed<=(adaptive?std::max(reset,previousDuration+.30):reset);
}
inline bool choose_alternate(bool followup,bool nextAlternate,int predictedSide){
    return followup?nextAlternate:predictedSide==1;
}
struct Threat{
    std::uint64_t id=0;
    double distance2=0.;
    bool committed=false,visible=false,facing=false;
};
inline bool eligible(const Threat& t,double maxDistance2){
    return t.id&&t.committed&&t.visible&&t.facing&&std::isfinite(t.distance2)&&
           t.distance2>=0.&&t.distance2<=maxDistance2;
}
inline bool better(const Threat& candidate,const Threat& best,double maxDistance2){
    if(!eligible(candidate,maxDistance2))return false;
    return !eligible(best,maxDistance2)||candidate.distance2<best.distance2||
           (candidate.distance2==best.distance2&&candidate.id<best.id);
}
// Timed defense is a perfect steel parry only with measured blade contact.
inline SwordDefenseResult authorize(SwordDefenseResult normal,bool steel,bool enabled=true){
    if(enabled&&!steel&&normal==SwordDefenseResult::Perfect)return SwordDefenseResult::Block;
    return normal;
}
inline bool contact_before_sample(double steel,double body){
    return std::isfinite(steel)&&std::isfinite(body)&&steel>=0.&&steel<=1.&&body>=0.&&body<=1.&&steel<=body;
}
// Bounded virtual rig target translation; forecast is only animation guidance.
inline contact::V limited_offset(contact::V delta,double limit){
    if(!delta.finite()||!std::isfinite(limit)||limit<0.)return {};
    const double n=delta.length();if(!std::isfinite(n)||n<=1e-12)return {};
    return delta*(std::min(n,limit)/n);
}
}
