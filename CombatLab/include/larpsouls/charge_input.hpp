#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include "larpsouls/technique.hpp"

namespace larpsouls::combat {

// Experimental input-only router: it emits intent, not damage or parry success.
// The game adapter must still check whether the actor may act and spend stamina.
enum class MouseButton { Left, Right };
enum class MouseIntent { NormalAttack, ParryRequested, ChargeStarted, SkillReleased, ChargeCancelled };
struct ChargeRules {
    Millis minimum_ms=350;
    Millis full_ms=1200;
    Millis parry_tap_maximum_ms=250; // 0 = no parry tap time limit
    bool release_left_only=false;  // false = release either button
};
struct Intent {
    MouseIntent kind;
    Millis at;
    Millis held_ms=0;
    int charge_permille=0;
};
inline bool valid(const ChargeRules& r) noexcept {
    return r.minimum_ms>=1&&r.full_ms>=r.minimum_ms&&r.full_ms<=10000&&
           r.parry_tap_maximum_ms>=0&&r.parry_tap_maximum_ms<=10000;
}
class ChargeInput {
public:
    explicit ChargeInput(ChargeRules rules={}) : rules_(rules),configured_(valid(rules)) {}
    bool configured()const noexcept{return configured_;}
    bool charging()const noexcept{return charging_;}
    int charge_permille(Millis now)const noexcept {
        if(!charging_||now<charge_start_)return 0;
        const Millis elapsed=std::min(now-charge_start_,rules_.full_ms);
        return static_cast<int>(elapsed*1000/rules_.full_ms);
    }
    // Adapter should deliver right-down before left-down if the events have
    // identical timestamps. Right-first preserves instant ordinary left attack.
    // Left-first never retroactively converts an attack into a second skill.
    std::optional<Intent> edge(MouseButton button,bool pressed,Millis now) noexcept {
        if(!configured_||now<0||now<last_time_)return std::nullopt;
        last_time_=now;
        bool& held=button==MouseButton::Left?left_:right_;
        if(held==pressed)return std::nullopt; // repeat or stale release
        held=pressed;
        if(lockout_){if(!left_&&!right_)lockout_=false;return std::nullopt;}
        if(charging_&&!pressed){
            if(rules_.release_left_only&&button==MouseButton::Right){
                // Right released first invalidates this chord. Require fresh press.
                return end_charge(now,false);
            }
            return end_charge(now,now-charge_start_>=rules_.minimum_ms);
        }
        if(pressed&&button==MouseButton::Right){
            if(left_){lockout_=true;parry_armed_=false;return std::nullopt;}
            parry_armed_=true;right_started_=now;return std::nullopt;
        }
        if(pressed&&button==MouseButton::Left){
            if(right_&&parry_armed_){
                parry_armed_=false;charging_=true;charge_start_=now;
                return Intent{MouseIntent::ChargeStarted,now};
            }
            return Intent{MouseIntent::NormalAttack,now};
        }
        if(!pressed&&button==MouseButton::Right&&parry_armed_){
            parry_armed_=false;
            const auto held_time=now-right_started_;
            if(!left_&&(rules_.parry_tap_maximum_ms==0||held_time<=rules_.parry_tap_maximum_ms))
                return Intent{MouseIntent::ParryRequested,now,held_time,0};
        }
        return std::nullopt;
    }
    // Call on death, focus loss, menu opening, or possession changes. Stale
    // releases cannot cast skills or request a parry. After a real engine
    // input flush, call reset_after_flush so a fresh press is not locked out.
    std::optional<Intent> cancel(Millis now) noexcept {
        if(now<0||now<last_time_)return std::nullopt;
        last_time_=now;
        std::optional<Intent> result;
        if(charging_)result=Intent{MouseIntent::ChargeCancelled,now,std::min(now-charge_start_,rules_.full_ms),charge_permille(now)};
        charging_=false;parry_armed_=false;lockout_=left_||right_;
        return result;
    }
    // Call only after the engine reports all input keys flushed/released.
    // This deliberately emits no action, even if a release was not delivered.
    void reset_after_flush() noexcept { left_=right_=charging_=parry_armed_=lockout_=false; }
private:
    std::optional<Intent> end_charge(Millis now,bool release) noexcept {
        const auto elapsed=std::min(now-charge_start_,rules_.full_ms);
        const auto strength=charge_permille(now);
        charging_=false;parry_armed_=false;lockout_=left_||right_;
        return Intent{release?MouseIntent::SkillReleased:MouseIntent::ChargeCancelled,now,elapsed,strength};
    }
    ChargeRules rules_;
    bool configured_=false,left_=false,right_=false,parry_armed_=false,charging_=false,lockout_=false;
    Millis last_time_=0,right_started_=0,charge_start_=0;
};
} // namespace larpsouls::combat
