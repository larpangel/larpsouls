#pragma once
#include <cstdint>
namespace larpsouls::enemy::boss {
enum class Move { Normal, Heavy, ComboA, ComboB, Skill };
struct Profile {
    bool medium, alternate, charge;
    double duration, cooldown, damage;
};
constexpr Profile profile(Move m) {
    switch(m) {
        case Move::Normal:return {false,false,false,1.10,.36,1.25};
        case Move::Heavy:return {true,false,false,1.65,.50,1.75};
        case Move::ComboA:return {false,false,false,.88,.06,1.0};
        case Move::ComboB:return {false,true,false,.82,.46,1.10};
        case Move::Skill:return {true,false,true,1.16,.70,2.25};
    }
    return {false,false,false,1.10,.36,1.25};
}
constexpr double charge_seconds=.65;
constexpr double medium_open=.280/.98,medium_close=.380/.98;
struct Cycle {
    unsigned next=0;
    Move current=Move::Normal;
    Move peek() const { return static_cast<Move>(next); }
    void started() { current=peek(); next=(next+1)%5; }
    // A perfect parry or interrupted first cut breaks the two-hit chain.
    void finished(bool perfect,bool completed) {
        if(current==Move::ComboA && (perfect||!completed))next=static_cast<unsigned>(Move::Skill);
    }
};
} // namespace larpsouls::enemy::boss
