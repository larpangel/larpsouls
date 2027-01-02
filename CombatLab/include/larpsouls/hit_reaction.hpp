#pragma once
#include <algorithm>
#include <cmath>
namespace larpsouls::reaction {
struct Result {
    bool apply=false,reset=false;
    float blend=0.f;
};
// Independent of movement/attack/evade/stagger rules. Visual fade may
// complete in the air but never requests simulation reset until grounded.
struct Recovery {
    double hp=-1.,started=-1.,duration=.18;
    float peak=0.f;
    bool parry=false;
    void begin_parry(double now,double health,int milliseconds,float weight) {
        if(!std::isfinite(now)||!std::isfinite(health)||health<=0.||
           !std::isfinite(weight)||weight<=0.f||weight>.65f)return;
        hp=health;started=now;duration=std::clamp(milliseconds,200,2000)/1000.;
        peak=weight;parry=true;
    }
    Result update(double now,double health,bool partial,bool grounded,float weight,int milliseconds) {
        if(!std::isfinite(now)||!std::isfinite(health)||health<=0.){
            hp=-1.;started=-1.;parry=false;return {};
        }
        const bool damaged=hp>0.&&health<hp;
        hp=health;
        if(!partial||!std::isfinite(weight)||weight<0.f||weight>.65f){
            started=-1.;parry=false;return {};
        }
        if(damaged&&weight>0.f&&!parry){
            started=now;duration=std::clamp(milliseconds,60,600)/1000.;peak=weight;
        }
        if(started<0.)return {};
        const double age=std::max(0.,now-started);
        const double hold=parry?.45:.25;
        const double remaining=1.-std::clamp((age/duration-hold)/(1.-hold),0.,1.);
        const bool reset=age>=duration&&grounded;
        if(reset){started=-1.;parry=false;}
        // Never increase stock weight if its own landing/reset already fades it.
        return {true,reset,std::min(weight,static_cast<float>(peak*remaining))};
    }
};
} // namespace larpsouls::reaction
