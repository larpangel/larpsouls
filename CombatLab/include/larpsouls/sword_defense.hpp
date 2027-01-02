#pragma once
#include <cmath>
namespace larpsouls::combat {
enum class SwordDefenseResult { Miss, Block, Perfect };
struct SwordDefenseRules {
    double perfect_seconds=.22, rearm_seconds=.45;
    double front_dot=.3420201433; // 140-degree facing cone
    float block_multiplier=.35f;
    int start_cost=3, block_cost=8;
};
// One perfect contact per physical press. Time is the host game clock, not
// frame count or wall time. Release/cancel never synthesizes a defense.
class SwordDefense {
public:
    bool can_begin(double now) const { return std::isfinite(now)&&!held_&&now>=next_; }
    bool begin(double now,const SwordDefenseRules& r={}) {
        if(!can_begin(now))return false;
        held_=true;used_=false;start_=now;next_=now+r.rearm_seconds;return true;
    }
    void end(){held_=false;used_=false;}
    bool held() const{return held_;}
    SwordDefenseResult classify(double now,double facing,const SwordDefenseRules& r={})const{
        if(!held_||!std::isfinite(now)||now<start_||!std::isfinite(facing)||facing<r.front_dot)
            return SwordDefenseResult::Miss;
        return !used_&&now-start_<=r.perfect_seconds?SwordDefenseResult::Perfect:SwordDefenseResult::Block;
    }
    void consume_perfect(){used_=true;}
private:
    bool held_=false,used_=false;
    double start_=0.,next_=0.;
};
}
