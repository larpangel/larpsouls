#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace larpsouls::initiative {
struct Action {
    std::uint64_t player=0,enemy=0;
    bool valid()const{return player&&enemy;}
    bool same(Action other)const{return player==other.player&&enemy==other.enemy;}
};
struct Speed {
    double player=0,enemy=0,seconds=0;
    bool valid()const{
        return seconds>=.012&&std::isfinite(seconds)&&player>=0&&enemy>=0&&
            std::isfinite(player)&&std::isfinite(enemy);
    }
};
// Integrate distance over simulation seconds, never average per-frame speeds.
// A partial current frame is supplied separately so no post-contact path enters.
struct History {
    struct Step {double dt=0,a=0,b=0;};
    static constexpr double span=.065;
    std::array<Step,96> ring{};
    int next=0,count=0;
    double end=-1.;
    Action key{};
    static bool usable(Step s){
        return s.dt>0&&s.dt<=.125&&s.a>=0&&s.b>=0&&s.a<=5000*s.dt&&s.b<=5000*s.dt;
    }
    void reset(){count=next=0;end=-1.;key={};}
    void begin(Action action,double start){
        if(!key.same(action)||!std::isfinite(start)||std::abs(end-start)>.0001)reset();
        key=action;end=start;
    }
    void append(Step s){
        if(!key.valid()||!usable(s)){reset();return;}
        ring[next]=s;next=(next+1)%int(ring.size());
        count=std::min(count+1,int(ring.size()));end+=s.dt;
    }
    Speed measure(Step partial)const{
        if(!key.valid()||!std::isfinite(end))return {};
        Speed out;
        auto take=[&](Step s){
            const double dt=std::min(span-out.seconds,s.dt);
            out.player+=s.a*(dt/s.dt);out.enemy+=s.b*(dt/s.dt);out.seconds+=dt;
        };
        if(partial.dt!=0.||partial.a!=0.||partial.b!=0.){
            if(!usable(partial))return {};
            take(partial);
        }
        for(int i=1;i<=count&&out.seconds<span;++i)
            take(ring[(next+int(ring.size())-i)%int(ring.size())]);
        if(out.seconds>0.){out.player/=out.seconds;out.enemy/=out.seconds;}
        return out;
    }
};
struct Rules {
    double playerMass=1.,enemyMass=1.,momentum=1.,phase=.12,dead=.12,recoil=1.;
    double fast=.14,mutual=.22,slow=.42;
};
enum class Outcome { Mutual, Player, Enemy };
struct Decision {
    double a=.5,b=.5,delayA=0,delayB=0,kickA=0,kickB=0;
    Outcome outcome=Outcome::Mutual;
    bool reliable=false;
};
inline double drive(double phase){
    const double x=std::clamp(phase,0.,1.);
    return 4.*x*(1.-x);
}
inline Decision resolve(Speed speed,double phaseA,double phaseB,const Rules& r){
    Decision d;
    const double a=speed.player*r.playerMass,b=speed.enemy*r.enemyMass;
    if(speed.valid()&&std::isfinite(a+b)&&a>=0&&b>=0&&a+b>1.e-6&&
       std::isfinite(phaseA)&&std::isfinite(phaseB)&&r.momentum>0&&r.phase>=0){
        const double secondary=std::min(r.phase,r.momentum*.35);
        const double diff=(r.momentum*((a-b)/(a+b))+secondary*(drive(phaseA)-drive(phaseB)))/
            (r.momentum+secondary);
        d.a=.5+.5*diff;d.b=.5-.5*diff;d.reliable=true;
        if(std::abs(diff)>r.dead+1.e-9)d.outcome=diff>0?Outcome::Player:Outcome::Enemy;
    }
    const bool p=d.outcome==Outcome::Player,e=d.outcome==Outcome::Enemy;
    d.delayA=p?r.fast:e?r.slow:r.mutual;d.delayB=e?r.fast:p?r.slow:r.mutual;
    d.kickA=std::clamp((p?3.:e?11.:6.)*r.recoil,0.,12.);
    d.kickB=std::clamp((e?3.:p?11.:6.)*r.recoil,0.,12.);
    return d;
}
// One gate per enemy. Mark only after the engine accepts the stop.
struct Gate {
    Action last{};
    bool accepts(Action action,bool enabled,bool live,bool measured,bool assisted,double rewind)const{
        return action.valid()&&!last.same(action)&&enabled&&live&&measured&&!assisted&&rewind==0.;
    }
};
}
