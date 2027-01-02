#pragma once
#include "larpsouls/charge_input.hpp"

namespace larpsouls::combat {

// Trial values only. Use the existing ChargeRules for the tap threshold.
struct ParryRules {
    Millis startup_ms = 60;
    Millis active_ms = 140;
    Millis recovery_ms = 300;
    Stamina cost = stamina_points(10);
};

struct ParryGate {
    bool can_act = false;
    bool attacking = false;
    bool charging = false;
    bool evading = false;

    bool clear() const noexcept {
        return can_act && !attacking && !charging && !evading;
    }
};

// Evidence for ONE fresh incoming contact, evaluated by the host at impact.
struct ParryContact {
    Millis at = -1;
    EntityId attacker = 0;
    bool parryable = false;
    bool facing = false;
    bool in_range = false;
    bool clear_path = false;
};

enum class ParryPhase { Ready, Startup, Active, Recovery };

class ParrySession {
public:
    ParryPhase phase(const Timeline& clock) const noexcept {
        const Millis now = clock.now();
        if (now >= ready_) return ParryPhase::Ready;
        if (closed_ || now >= end_) return ParryPhase::Recovery;
        return now < open_ ? ParryPhase::Startup : ParryPhase::Active;
    }

    // Also gate the host's normal, chord and evade entry points with this.
    bool busy(const Timeline& clock) const noexcept {
        return clock.now() < ready_;
    }

    bool start(const Intent& tap, const ParryRules& rules,
               const ParryGate& gate, Timeline& clock) noexcept {
        const Millis now = clock.now();
        if (tap.kind != MouseIntent::ParryRequested || tap.at != now ||
            tap.held_ms < 0 || tap.held_ms > now || !gate.clear() || busy(clock) ||
            clock.phase() != Phase::Ready || !clock.configured()) return false;

        if (rules.startup_ms < 0 || rules.startup_ms > 10000 ||
            rules.active_ms <= 0 || rules.active_ms > 10000 ||
            rules.recovery_ms < 0 || rules.recovery_ms > 10000 ||
            rules.cost < 0 || rules.cost > stamina_points(10000)) return false;
        const Millis total = rules.startup_ms + rules.active_ms + rules.recovery_ms;
        if (now > (std::numeric_limits<Millis>::max)() - total) return false;
        if (!clock.try_spend_external(rules.cost)) return false;

        open_ = now + rules.startup_ms;
        end_ = open_ + rules.active_ms;
        ready_ = now + total;
        closed_ = false;
        return true;
    }

    // True suppresses only this contact. The original ready time never moves.
    bool consume(const ParryContact& hit, const ParryGate& gate,
                 const Timeline& clock) noexcept {
        if (!gate.clear() || clock.phase() != Phase::Ready) {
            interrupt();
            return false;
        }
        if (phase(clock) != ParryPhase::Active || hit.at != clock.now() ||
            !hit.attacker || !hit.parryable || !hit.facing ||
            !hit.in_range || !hit.clear_path) return false;
        closed_ = true;
        return true;
    }

    void interrupt() noexcept { closed_ = true; }
    void reset() noexcept { *this = ParrySession{}; }

private:
    Millis open_ = 0;
    Millis end_ = 0;
    Millis ready_ = 0;
    bool closed_ = true;
};

} // namespace larpsouls::combat
