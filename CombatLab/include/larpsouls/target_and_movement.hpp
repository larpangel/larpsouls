#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>
#include "larpsouls/technique.hpp"

namespace larpsouls::combat {

// Target observations come from the game (valid actor ID, measured camera
// angle/range and visibility trace), not an input simulator or aim assist.
struct TargetObservation {
    EntityId id=0;
    double distance_cm=0;
    double signed_angle_deg=0;
    bool visible=false;
    bool eligible=false;
};
struct LockRules {
    double acquire_cm=1000;
    double acquire_half_angle_deg=55;
    double retain_cm=1250;
    double centering_weight=.75; // prefer center, not automatic nearest
    Millis occlusion_grace_ms=300;
};
inline bool valid(const LockRules& r) noexcept {
    return std::isfinite(r.acquire_cm)&&r.acquire_cm>0&&r.acquire_cm<=10000&&
        std::isfinite(r.acquire_half_angle_deg)&&r.acquire_half_angle_deg>0&&r.acquire_half_angle_deg<=180&&
        std::isfinite(r.retain_cm)&&r.retain_cm>=r.acquire_cm&&r.retain_cm<=15000&&
        std::isfinite(r.centering_weight)&&r.centering_weight>=0&&r.centering_weight<=1&&
        r.occlusion_grace_ms>=0&&r.occlusion_grace_ms<=10000;
}
inline bool valid(const TargetObservation& t) noexcept {
    return t.id!=0&&t.eligible&&std::isfinite(t.distance_cm)&&t.distance_cm>=0&&
        std::isfinite(t.signed_angle_deg)&&std::abs(t.signed_angle_deg)<=180;
}
inline std::optional<EntityId> choose_target(const LockRules& r,const std::vector<TargetObservation>& observations){
    if(!valid(r))return std::nullopt;
    double best_score=std::numeric_limits<double>::infinity();
    std::optional<EntityId> best;
    std::unordered_set<EntityId> seen;
    for(const auto& t:observations){
        if(t.id!=0&&!seen.insert(t.id).second)return std::nullopt; // ambiguous snapshot
        if(!valid(t)||!t.visible||t.distance_cm>r.acquire_cm||std::abs(t.signed_angle_deg)>r.acquire_half_angle_deg)continue;
        const double score=r.centering_weight*std::abs(t.signed_angle_deg)/r.acquire_half_angle_deg+
            (1-r.centering_weight)*t.distance_cm/r.acquire_cm;
        if(!best||score<best_score-1e-12||(std::abs(score-best_score)<=1e-12&&t.id<*best)){
            best_score=score;best=t.id;
        }
    }
    return best;
}

class LockTracker {
public:
    explicit LockTracker(LockRules rules={}) : rules_(rules),configured_(valid(rules)) {}
    std::optional<EntityId> target()const noexcept{return locked_;}
    bool visible()const noexcept{return locked_.has_value()&&visible_;}
    // Q toggles. Tracking never silently reacquires or rotates the view.
    bool toggle(const std::vector<TargetObservation>& observed){
        if(locked_){clear();return true;}
        if(!configured_)return false;
        locked_=choose_target(rules_,observed);
        visible_=locked_.has_value();
        return locked_.has_value();
    }
    // Retain lock while moving around a target. Visibility loss grants only a
    // short grace to avoid flicker, but "visible" is false immediately, so no
    // through-wall attack or steering should use it. Release on invalid/out-of-range.
    bool update(Millis delta,const std::vector<TargetObservation>& observed){
        if(delta<0||delta>60000)return false;
        if(!locked_)return true;
        const TargetObservation* found=nullptr;
        for(const auto& o:observed)if(o.id==*locked_){
            if(found){clear();return false;} // ambiguous duplicate observation
            found=&o;
        }
        if(!found||!valid(*found)||found->distance_cm>rules_.retain_cm){clear();return true;}
        if(found->visible){occluded_ms_=0;visible_=true;}
        else {
            visible_=false;
            occluded_ms_=std::min<Millis>(rules_.occlusion_grace_ms,occluded_ms_+delta);
            if(occluded_ms_>=rules_.occlusion_grace_ms)clear();
        }
        return true;
    }
    void clear() noexcept{locked_.reset();occluded_ms_=0;visible_=false;}
private:
    LockRules rules_;
    bool configured_,visible_=false;
    Millis occluded_ms_=0;
    std::optional<EntityId> locked_;
};

// Mobility intent, not a physical movement component and not an iframe grant.
struct Direction2 {double x=0,y=0;};
struct EvadeRules {
    double distance_cm=220;
    Millis duration_ms=280;
    Millis recovery_ms=180;
    Stamina cost=stamina_points(14);
};
struct EvadeIntent { Direction2 local_direction; double requested_distance_cm; Millis duration_ms; Millis recovery_ms; Stamina cost; };
inline bool valid(const EvadeRules& r) noexcept {
    return std::isfinite(r.distance_cm)&&r.distance_cm>0&&r.distance_cm<=1000&&
      r.duration_ms>0&&r.duration_ms<=2000&&r.recovery_ms>=0&&r.recovery_ms<=3000&&
      r.cost>=0&&r.cost<=stamina_points(10000);
}
inline std::optional<EvadeIntent> request_evade(const EvadeRules& r,Direction2 input,bool grounded,bool can_act,Stamina available) noexcept{
    if(!valid(r)||!grounded||!can_act||available<r.cost||!std::isfinite(input.x)||!std::isfinite(input.y))return std::nullopt;
    // Camera-local x=right, y=forward. Neutral chooses a backward step.
    // Normalize to avoid diagonal movement becoming faster. Reject invalid magnitudes.
    const double length=std::hypot(input.x,input.y);
    if(!std::isfinite(length))return std::nullopt;
    if(length<1e-5)input={0,-1};
    else {input.x/=length;input.y/=length;}
    return EvadeIntent{input,r.distance_cm,r.duration_ms,r.recovery_ms,r.cost};
}
class SprintPreference {
public:
    bool desired()const noexcept{return desired_;}
    // Edge dedup: Ctrl is a toggle, not a hold.
    bool ctrl_edge(bool down) noexcept {
        if(down==held_)return false;
        held_=down;
        if(down){desired_=!desired_;return true;}
        return false;
    }
    bool active(bool moving,bool grounded,bool action_allows_sprint,bool has_stamina)const noexcept{
        return desired_&&moving&&grounded&&action_allows_sprint&&has_stamina;
    }
    void reset_after_input_flush() noexcept{held_=false;desired_=false;}
private: bool desired_=false,held_=false;
};
} // namespace larpsouls::combat
