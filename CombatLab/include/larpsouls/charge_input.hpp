#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include "larpsouls/technique.hpp"

namespace larpsouls::combat {

// Input-only router: emits intent, never damage, stamina spending or parry
// success. The host supplies eligibility and is still the action authority.
enum class MouseButton { Left, Right, SkillKey };
enum class ChargeMode { DedicatedKey, HoldLeft, LegacyChord };
enum class MouseIntent { NormalAttack, ParryRequested, ChargeStarted, SkillReleased, ChargeCancelled };
struct ChargeRules {
    Millis minimum_ms=350;
    Millis full_ms=1200;
    Millis parry_tap_maximum_ms=250; // 0 = no parry tap time limit
    bool release_left_only=false;  // legacy chord only
    Millis hold_threshold_ms=140; // LMB tap/hold discrimination
};
struct Intent {
    MouseIntent kind;
    Millis at;
    Millis held_ms=0;
    int charge_permille=0;
};
inline bool valid(const ChargeRules& r) noexcept {
    return r.minimum_ms>=1&&r.full_ms>=r.minimum_ms&&r.full_ms<=10000&&
           r.parry_tap_maximum_ms>=0&&r.parry_tap_maximum_ms<=10000&&
           r.hold_threshold_ms>=1&&r.hold_threshold_ms<=1000;
}
inline bool valid(ChargeMode m,const ChargeRules& r) noexcept {
    switch(m) {
        case ChargeMode::DedicatedKey:case ChargeMode::LegacyChord:return valid(r);
        case ChargeMode::HoldLeft:return valid(r)&&r.hold_threshold_ms<r.minimum_ms;
    }
    return false;
}
class ChargeInput {
public:
    // Backwards-compatible portable default; the Unreal host explicitly
    // chooses the user's saved control mode on attachment.
    explicit ChargeInput(ChargeRules rules={},ChargeMode mode=ChargeMode::LegacyChord)
        : rules_(rules),mode_(mode),configured_(valid(mode,rules)) {}
    bool configured()const noexcept{return configured_;}
    bool charging()const noexcept{return charging_;}
    ChargeMode mode()const noexcept{return mode_;}
    bool held()const noexcept{return left_||right_||skill_;}
    // Reconfigure only while the gesture is entirely neutral. Never change
    // the meaning of an already-pressed button or an accepted action.
    bool set_rules(ChargeRules rules,Millis now) noexcept {
        if(!valid(mode_,rules)||now<0||now<last_time_||held()||charging_||pending_left_||lockout_)return false;
        rules_=rules;configured_=true;last_time_=now;return true;
    }
    int charge_permille(Millis now)const noexcept {
        if(!charging_||now<charge_start_)return 0;
        return strength(now-charge_start_);
    }
    // Caller must cancel/rearm held keys when changing modes. Keeping held
    // bits on mode changes ensures releases cannot be reinterpreted.
    std::optional<Intent> set_mode(ChargeMode mode,Millis now) noexcept {
        if(!valid(mode,rules_)||now<0||now<last_time_||mode==mode_)return std::nullopt;
        const auto result=cancel(now);
        mode_=mode;configured_=true;
        return result;
    }
    // Tick once at the host clock. HoldLeft processes edges first and
    // uses tap discrimination for fresh presses. Recovery holds are charge-only.
    std::optional<Intent> advance(Millis now,bool eligible=true) noexcept {
        if(!configured_||now<0||now<last_time_)return std::nullopt;
        last_time_=now;
        if(!eligible)return pause_for_action(now);
        if(mode_==ChargeMode::HoldLeft&&pending_left_&&left_&&!lockout_&&
           (waiting_left_||now-left_started_>=rules_.hold_threshold_ms)) {
            const Millis start=waiting_left_?now:left_started_;
            waiting_left_=false;pending_left_=false;charging_=true;charge_start_=start;
            return Intent{MouseIntent::ChargeStarted,now,
                std::min(now-charge_start_,rules_.full_ms),charge_permille(now)};
        }
        return std::nullopt;
    }
    // The legacy mode alone requires right-down first for same-frame chord
    // presses. A second held action never retroactively converts a normal
    // attack or fires a second skill. Only HoldLeft can wait for recovery.
    std::optional<Intent> edge(MouseButton button,bool pressed,Millis now,bool eligible=true) noexcept {
        if(!configured_||now<0||now<last_time_)return std::nullopt;
        last_time_=now;
        // Track a previous-mode E release even after switching away from E.
        if(button==MouseButton::SkillKey&&mode_!=ChargeMode::DedicatedKey&&!skill_)return std::nullopt;
        bool& down=button==MouseButton::Left?left_:button==MouseButton::Right?right_:skill_;
        if(down==pressed)return std::nullopt;
        down=pressed;
        if(lockout_){if(!held())lockout_=false;return std::nullopt;}
        if(mode_==ChargeMode::HoldLeft) {
            // The bridge drops guard on LMB down. An overlapping RMB must
            // neither steal that hold nor produce a second parry on release.
            if(button==MouseButton::Left&&pressed) {
                parry_armed_=false;
                pending_left_=true;waiting_left_=!eligible;left_started_=now;
                return std::nullopt;
            }
            if(button==MouseButton::Right&&(left_||!eligible)) {
                parry_armed_=false;
                return std::nullopt;
            }
            if(button==MouseButton::Left&&waiting_left_) {
                waiting_left_=pending_left_=false;
                return std::nullopt;
            }
        }
        if(!eligible)return pause_for_action(now);
        if(charging_) {
            if(pressed)return std::nullopt;
            if(mode_==ChargeMode::DedicatedKey&&button!=MouseButton::SkillKey)return std::nullopt;
            if(mode_==ChargeMode::HoldLeft&&button!=MouseButton::Left)return std::nullopt;
            if(mode_==ChargeMode::LegacyChord&&rules_.release_left_only&&button==MouseButton::Right)
                return end_charge(now,false);
            return end_charge(now,now-charge_start_>=rules_.minimum_ms);
        }
        if(pressed&&button==MouseButton::Right) {
            if(left_||skill_){suppress_gesture();return std::nullopt;}
            parry_armed_=true;right_started_=now;return std::nullopt;
        }
        if(!pressed&&button==MouseButton::Right&&parry_armed_) {
            parry_armed_=false;
            const auto held_time=now-right_started_;
            if(!left_&&!skill_&&(rules_.parry_tap_maximum_ms==0||held_time<=rules_.parry_tap_maximum_ms))
                return Intent{MouseIntent::ParryRequested,now,held_time,0};
            return std::nullopt;
        }
        if(mode_==ChargeMode::LegacyChord) {
            if(pressed&&button==MouseButton::Left) {
                if(right_&&parry_armed_)return begin_charge(now,now);
                return Intent{MouseIntent::NormalAttack,now};
            }
            return std::nullopt;
        }
        if(mode_==ChargeMode::DedicatedKey) {
            if(pressed&&button==MouseButton::SkillKey) {
                if(left_||right_){suppress_gesture();return std::nullopt;}
                return begin_charge(now,now);
            }
            if(pressed&&button==MouseButton::Left) {
                if(skill_){suppress_gesture();return std::nullopt;}
                if(right_)suppress_gesture(); // LMB still attacks; no second RMB preview.
                return Intent{MouseIntent::NormalAttack,now};
            }
            return std::nullopt;
        }
        // Hold-left mode: delay the normal attack until a short release.
        // The charge minimum and fullness count from the original press,
        // not from the later charge-cue threshold.
        if(!pressed&&button==MouseButton::Left&&pending_left_) {
            pending_left_=false;
            const Millis elapsed=now-left_started_;
            if(elapsed<rules_.hold_threshold_ms)return Intent{MouseIntent::NormalAttack,now,elapsed,0};
            // Normally advance() has started the visible cue. If a tick
            // skipped the threshold, still classify the release by actual
            // elapsed time (never turn a late release into a normal attack).
            parry_armed_=false;
            return Intent{elapsed>=rules_.minimum_ms?MouseIntent::SkillReleased:MouseIntent::ChargeCancelled,
                now,std::min(elapsed,rules_.full_ms),strength(elapsed)};
        }
        return std::nullopt;
    }
    // Called only in live gameplay, after real edges and the host rearm gate.
    std::optional<Intent> poll_left(bool down,Millis now,bool eligible) noexcept {
        if(mode_!=ChargeMode::HoldLeft||!configured_||now<last_time_||now<0)return std::nullopt;
        if(!down&&left_) {
            // Missing release: cancel rather than firing a stale cast.
            left_=false;
            return cancel(now);
        }
        if(down&&!left_)edge(MouseButton::Left,true,now,eligible);
        return advance(now,eligible);
    }
    // Gameplay restrictions can end without a new button edge. Only retain
    // the physical hold, never charge progress, a tap or a released attack.
    std::optional<Intent> pause_for_action(Millis now) noexcept {
        if(now<0||now<last_time_)return std::nullopt;
        if(mode_!=ChargeMode::HoldLeft||lockout_)return cancel(now);
        last_time_=now;
        parry_armed_=false;
        std::optional<Intent> result;
        if(charging_)result=end_charge(now,false);
        pending_left_=waiting_left_=left_;
        return result;
    }
    // Focus loss, menu, interruption or canceled Enhanced Input are not
    // releases. Never convert an interrupted charge/tap to another intent.
    std::optional<Intent> cancel(Millis now) noexcept {
        if(now<0||now<last_time_)return std::nullopt;
        last_time_=now;
        std::optional<Intent> result;
        if(charging_)result=Intent{MouseIntent::ChargeCancelled,now,std::min(now-charge_start_,rules_.full_ms),charge_permille(now)};
        charging_=false;pending_left_=waiting_left_=false;parry_armed_=false;lockout_=held();
        return result;
    }
    // Only after an engine input flush/rearm. Emits no action.
    void reset_after_flush() noexcept {left_=right_=skill_=charging_=pending_left_=waiting_left_=parry_armed_=lockout_=false;}
private:
    int strength(Millis elapsed)const noexcept {
        return static_cast<int>(std::min(std::max<Millis>(0,elapsed),rules_.full_ms)*1000/rules_.full_ms);
    }
    void suppress_gesture()noexcept {lockout_=held();pending_left_=false;parry_armed_=false;}
    std::optional<Intent> begin_charge(Millis now,Millis start)noexcept {
        parry_armed_=false;pending_left_=false;charging_=true;charge_start_=start;
        return Intent{MouseIntent::ChargeStarted,now};
    }
    std::optional<Intent> end_charge(Millis now,bool release) noexcept {
        const auto elapsed=std::min(now-charge_start_,rules_.full_ms);
        const auto progress=charge_permille(now);
        charging_=false;pending_left_=false;parry_armed_=false;lockout_=mode_!=ChargeMode::HoldLeft&&held();
        return Intent{release?MouseIntent::SkillReleased:MouseIntent::ChargeCancelled,now,elapsed,progress};
    }
    ChargeRules rules_;
    ChargeMode mode_;
    bool configured_=false,left_=false,right_=false,skill_=false,pending_left_=false,waiting_left_=false,parry_armed_=false,charging_=false,lockout_=false;
    Millis last_time_=0,right_started_=0,left_started_=0,charge_start_=0;
};
} // namespace larpsouls::combat
