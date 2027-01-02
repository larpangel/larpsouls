#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::combat::animation {
inline double speed(double overrideRate,double normalSeconds){
    if(std::isfinite(overrideRate)&&overrideRate>0.)return std::clamp(overrideRate,.35,1.5);
    if(!std::isfinite(normalSeconds))normalSeconds=1.2;
    return .60/std::clamp(normalSeconds,.7,1.65);
}
// Authored normal game animations retain their keyframe phase order.
// Allocate 20% of time to wind-up, 42% to the active visual slash, 38% to recovery.
struct PhaseClock {
    double open=0.,close=1.;
    bool valid()const{return open>.001&&close<.999&&close>open+.001;}
    double time(double p)const{
        p=std::clamp(p,0.,1.);
        if(!valid())return p;
        if(p<open)return .20*p/open;
        if(p<close)return .20+.42*(p-open)/(close-open);
        return .62+.38*(p-close)/(1.-close);
    }
    double phase(double t)const{
        t=std::clamp(t,0.,1.);
        if(!valid())return t;
        if(t<.20)return open*t/.20;
        if(t<.62)return open+(close-open)*(t-.20)/.42;
        return close+(1.-close)*(t-.62)/.38;
    }
    double rate(double p)const{
        if(!valid())return 1.;
        return p<open?open/.20:p<close?(close-open)/.42:(1.-close)/.38;
    }
    double advance(double p,double dt,double duration)const{
        return duration>0.?phase(time(p)+std::max(0.,dt)/duration):p;
    }
    double rate_for_step(double p,double dt,double duration)const{
        if(!valid()||!std::isfinite(dt)||dt<=0.||duration<=0.)return rate(p);
        if(time(p)+dt/duration>=1.)return rate(p); // let montage finish normally
        return (advance(p,dt,duration)-p)*duration/dt;
    }
    // Small bounded catch-up toward the action's elapsed game clock, without
    // teleporting montage position or increasing the native collision tolerance.
    double rate_for_elapsed(double p,double elapsed,double dt,double duration)const{
        const double base=rate_for_step(p,dt,duration);
        if(!valid()||!std::isfinite(elapsed)||!std::isfinite(dt)||dt<=0.||duration<=0.||elapsed<0.)return base;
        if(elapsed+dt>=duration)return base;
        const double wanted=(phase((elapsed+dt)/duration)-p)*duration/dt;
        return std::clamp(wanted,base*.70,base*1.30);
    }
    double horizon(double p,double duration,double endPhase,double maxSeconds)const{
        return std::max(0.,std::min(maxSeconds,(time(std::min(endPhase,p+.249))-time(p))*duration));
    }
};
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
