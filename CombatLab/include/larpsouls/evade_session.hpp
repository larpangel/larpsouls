#pragma once
#include "larpsouls/dodge_clock.hpp"
#include "larpsouls/target_and_movement.hpp"

namespace larpsouls::combat {

// The merged dodge uses the contributed absolute clock and one authoritative
// technique Timeline for time/stamina. No root motion, HP or second pool here.
class EvadeSession {
public:
    bool active(Millis now) const noexcept { return !interrupted_ && clock_.IsActive(static_cast<double>(now)); }
    bool busy(Millis now) const noexcept {
        return clock_.IsActive(static_cast<double>(now)) || clock_.IsRecovering(static_cast<double>(now));
    }
    bool recovering(Millis now) const noexcept { return busy(now) && !active(now); }

    // Edge is consumed even when denied; no implicit buffering or held-repeat.
    // apply_motion is a synchronous adapter callback, no reentrancy or mutation
    // of Timeline. False means physical motion was not accepted: no cooldown/cost.
    template<class Apply>
    bool edge(bool down, const EvadeRules& rules, Direction2 direction,
              bool grounded, bool can_act, Timeline& pool, Apply apply_motion) {
        if (down == held_) return false;
        held_ = down;
        if (!down || pool.phase() != Phase::Ready || busy(pool.now()) || !pool.configured()) return false;
        const auto intent = request_evade(rules, direction, grounded, can_act, pool.stamina());
        if (!intent || pool.now() > 9007199254730000LL) return false;
        auto candidate = clock_;
        if (!candidate.TryStart(static_cast<double>(pool.now()),
                                static_cast<double>(intent->duration_ms),
                                static_cast<double>(intent->recovery_ms))) return false;
        if (!apply_motion(*intent)) return false;
        if (!pool.try_spend_external(intent->cost)) return false; // preconditions guarantee success
        clock_ = candidate;
        interrupted_ = false;
        return true;
    }
    // Interrupt stops motion but retains original cooldown. Only clearing the
    // entire experiment/possession may reset the clock and stamina together.
    void interrupt() noexcept { interrupted_ = true; }
    void reset_input_after_flush() noexcept { held_ = false; }

    // Integrate shared stamina without frame-size-dependent regen at the
    // recovery boundary. Combine with the caller's ordinary regen suspension.
    bool advance(Timeline& pool, Millis delta, bool external_suspend=false) {
        if(delta<0||delta>60000||!pool.configured()||
           pool.now()>std::numeric_limits<Millis>::max()-delta-10000)return false;
        const auto blocked = busy(pool.now()) ?
            std::min(delta,static_cast<Millis>(clock_.ReadyTime())-pool.now()) : 0;
        pool.set_regeneration_suspended(external_suspend || blocked>0);
        if(!pool.advance(blocked))return false;
        pool.set_regeneration_suspended(external_suspend || busy(pool.now()));
        return pool.advance(delta-blocked);
    }
private:
    FDodgeClock clock_;
    bool held_=false,interrupted_=false;
};

} // namespace larpsouls::combat
