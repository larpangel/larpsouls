#pragma once
#include "contact_geometry.hpp"
#include "sword_defense.hpp"
#include <string_view>
namespace larpsouls::combat::adaptive_guard {
// Virtual mannequin guard presentation; never changes collision authority.
struct PoseTuning {
    double horizon, gap, shift, turn, follow, blend, raise;
    double shoulder, elbow, wrist, minReachDot;
};
inline constexpr PoseTuning pose_tuning(bool responsive){
    return responsive ? PoseTuning{.65,110.,50.,60.,32.,34.,28.,72.,82.,52.,-.08}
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
// One virtual animation correction per matching pair of authored actions.
// Smooth envelope returns to zero before the next action, never changes hit rules.
inline double micro_envelope(double age,double eta){
    if(!std::isfinite(age)||!std::isfinite(eta)||age<0.||eta<.055||eta>.35)return 0.;
    const auto smooth=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
    return smooth(age/std::min(.09,eta*.75))*(1.-smooth((age-eta-.035)/.12));
}
// Select a virtual guard animation for the committed clip. A known A is
// always high; B is unchanged; an unclassified clip may use the high
// silhouette only with a clear measured/forecast left-to-right visual path.
enum class GuardClipFamily { Unknown, A, B };
inline GuardClipFamily guard_clip_family(std::string_view name){
    if(name.substr(0,12)=="GS_Attack_A_")return GuardClipFamily::A;
    if(name.substr(0,12)=="GS_Attack_B_")return GuardClipFamily::B;
    return GuardClipFamily::Unknown;
}
// A continuous visual-only transition from the actual contact pose to
// its already-selected high-guard presentation, never a collision sample.
inline double guard_contact_visual_blend(double age){
    if(!std::isfinite(age)||age<=0.)return 0.;
    const double t=std::clamp(age/.055,0.,1.);
    return t*t*(3.-2.*t);
}
inline bool prefer_high_guard(bool clipA,bool clipB,double leftStart,double travelRight){
    if(clipA)return true;
    if(!std::isfinite(leftStart)||!std::isfinite(travelRight))return false;
    // For a known B, require an unmistakable predicted crossing of
    // the defender's virtual center plane. Otherwise preserve its guard.
    if(clipB)return leftStart<-28.&&travelRight>38.&&leftStart+travelRight>0.;
    return leftStart<-16.&&travelRight>24.;
}
inline bool begin_guard_plan(bool samePlan,bool high,double now,double next){
    return !samePlan&&(high||(std::isfinite(now)&&std::isfinite(next)&&now>=next));
}
inline double guard_visual_weight(double assist,double raise,double choice,bool high){
    if(!std::isfinite(assist)||!std::isfinite(raise)||!std::isfinite(choice))return 0.;
    assist=std::clamp(assist,0.,1.);raise=std::clamp(raise,0.,1.);choice=std::clamp(choice,0.,1.);
    return (high?std::min(assist,raise):assist*raise)*choice;
}
inline bool latch_same(std::uint64_t target,std::uint64_t serial,std::uint64_t savedTarget,std::uint64_t savedSerial){
    return target!=0&&target==savedTarget&&serial==savedSerial;
}
// Game animation seconds; normal enemy and player attacks use the same clock.
inline double enemy_clip_base(bool medium){return medium?.78:.60;}
inline bool history_sample(double age,double limitMS,double phase,double lo,double hi){
    return std::isfinite(age)&&std::isfinite(limitMS)&&std::isfinite(phase)&&limitMS>0.&&
           age>0.&&age<=std::clamp(limitMS,0.,200.)/1000.+1e-9&&phase>=lo&&phase<hi;
}
inline double deflect_scale(bool confirmed){return confirmed?.35:1.;}
// Arcade parry envelope: a large virtual guard volume on a fresh timed press,
// smoothly decaying to the ordinary measured guard tolerance. No lingering bonus.
inline double parry_radius(double elapsed,double window,double regular,double peak,bool available){
    if(!std::isfinite(regular)||regular<0.)regular=0.;
    if(!available||!std::isfinite(elapsed)||!std::isfinite(window)||!std::isfinite(peak)||
       elapsed<0.||window<=0.||elapsed>=window||peak<=regular)return regular;
    const double u=std::clamp(elapsed/window,0.,1.);
    return regular+(std::clamp(peak,regular,120.)-regular)*(1.-u*u*(3.-2.*u));
}
// Current side must be in its valid measured interval. Historical side may be in recovery, but still committed and unspent.
inline bool history_window(bool currentActive,bool otherCommitted,bool otherSpent,double ms){
    return currentActive&&otherCommitted&&!otherSpent&&std::isfinite(ms)&&ms>0.;
}
inline constexpr PoseTuning wide_pose_tuning(){
    auto p=pose_tuning(true);p.shoulder=110.;p.elbow=100.;p.wrist=95.;p.minReachDot=-.80;return p;
}
// A virtual avatar pose score, not a physical combat model. Gap dominates;
// when reachable alternatives are similar, prefer the crossed silhouette.
inline double guard_pose_score(double gap,double targetError,double absDot){
    if(!std::isfinite(gap)||!std::isfinite(targetError)||!std::isfinite(absDot)||gap<0.||targetError<0.)return 1.e20;
    const double penalty=7.*std::pow(std::max(0.,std::clamp(absDot,0.,1.)-.20),2.);
    return gap+.08*targetError+penalty;
}
// Additional stylized A-pose silhouette preference in the virtual avatar rig.
inline double high_guard_pose_score(double gap,double targetError,double absDot,double signedFit,double heightError){
    if(!std::isfinite(signedFit)||!std::isfinite(heightError)||heightError<0.)return 1.e20;
    return guard_pose_score(gap,targetError,absDot)+28.*(1.-std::clamp(signedFit,-1.,1.))+.30*heightError;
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
// Experimental guard requires virtual steel contact for both outcomes.
inline SwordDefenseResult authorize(SwordDefenseResult normal,bool steel,bool enabled=true){
    if(enabled&&!steel)return SwordDefenseResult::Miss;
    return normal;
}
// A forecast or early steel lead cannot award a player parry before the
// incoming authored gameplay swing interval has actually begun.
inline bool guard_swing_started(double phase,double open,double close){
    return std::isfinite(phase)&&std::isfinite(open)&&std::isfinite(close)&&
        open>=0.&&open<close&&close<=1.&&phase>=open&&phase<=close;
}
inline bool contact_before_sample(double steel,double body){
    return std::isfinite(steel)&&std::isfinite(body)&&steel>=0.&&steel<=1.&&body>=0.&&body<=1.&&steel<=body;
}
// A frame-rate-independent slew cap on the interpolated virtual mannequin target.
inline double pose_slew(double alpha,double dt,double distance,double radians){
    if(!std::isfinite(alpha)||!std::isfinite(dt)||!std::isfinite(distance)||!std::isfinite(radians)||
       dt<=0.||distance<0.||radians<0.)return 0.;
    double a=std::clamp(alpha,0.,1.);
    if(distance>1e-9)a=std::min(a,330.*dt/distance);
    if(radians>1e-9)a=std::min(a,9.*dt/radians);
    return a;
}
// Bounded virtual rig target translation; forecast is only animation guidance.
inline contact::V limited_offset(contact::V delta,double limit){
    if(!delta.finite()||!std::isfinite(limit)||limit<0.)return {};
    const double n=delta.length();if(!std::isfinite(n)||n<=1e-12)return {};
    return delta*(std::min(n,limit)/n);
}
}
