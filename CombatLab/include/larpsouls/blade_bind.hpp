#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace larpsouls::combat::bind {
enum class Result { Idle, Running, Player, Enemy, Draw, Cancelled };
// Game-time clock: every count comes from a new press/release edge, not frame rate.
struct Contest {
    double start_at=0., duration=1.4, rate=5.0, first=.12, last_press=-1e9, now_at=0.;
    int player=0, enemy=0;
    bool held=false;
    Result result=Result::Idle;
    bool start(double now,double seconds,double cps,std::uint64_t seed,bool already_held=false) {
        if(result==Result::Running||!std::isfinite(now)||!std::isfinite(seconds)||!std::isfinite(cps)||
           seconds<.6||seconds>2.||cps<1.||cps>10.)return false;
        start_at=now_at=now;duration=seconds;rate=cps;first=(.60+.08*double(seed%7))/rate;
        last_press=now-1.;held=already_held;player=enemy=0;result=Result::Running;return true;
    }
    void update(double now) {
        if(result!=Result::Running||!std::isfinite(now)||now<now_at)return;
        now_at=now;
        const double elapsed=std::min(duration,now-start_at);
        // A fixed schedule with a seeded reaction offset, independent of tick size.
        enemy=elapsed>=first?1+int(std::floor((elapsed-first)*rate+1e-9)):0;
        if(now-start_at>=duration)result=player>enemy?Result::Player:player<enemy?Result::Enemy:Result::Draw;
    }
    bool edge(bool down,double now) {
        if(result!=Result::Running||!std::isfinite(now)||now<now_at)return false;
        update(now);
        if(result!=Result::Running)return false;
        if(down==held)return false;
        held=down;
        if(!down||now-last_press<.085-1e-9)return false;
        last_press=now;++player;return true;
    }
    double pressure()const {return std::clamp((player-enemy)/4.,-1.,1.);}
    double remaining(double now)const {
        return result==Result::Running&&std::isfinite(now)?std::clamp(start_at+duration-now,0.,duration):0.;
    }
    void cancel(){if(result==Result::Running)result=Result::Cancelled;held=false;}
};
}
