#pragma once
#include "larpsouls/blade_sweep.hpp"
#include <cstdint>

namespace larpsouls::enemy {
enum class Plan { Wait, Pursue, Face, Strike, Separate };
enum class Stage { Ready, Windup, Active, Recovery, Cooldown, Stagger };

struct Rules {
    double acquire = 1600;
    double commit = 148;
    double limit = 215;
    double crowd = 94;
    double facing = .85;
    double cooldown = .26;
    double stagger = .85;
    double duration = 1.12;
    bool valid() const {
        return crowd > 0 && crowd < commit && commit <= limit && limit < acquire &&
               acquire <= 10000 && facing >= 0 && facing <= 1 &&
               cooldown >= 0 && cooldown <= 5 && stagger > 0 && stagger <= 5 &&
               duration >= .5 && duration <= 3;
    }
};

struct Duel {
    std::uint64_t serial = 0;
    double ready_at = 0;
    double previous = 0;
    double open = 0;
    double close = 0;
    bool running = false;
    bool spent = false;
    bool stunned = false;

    Stage stage(double now) const {
        if (!running) {
            if (now >= ready_at) return Stage::Ready;
            return stunned ? Stage::Stagger : Stage::Cooldown;
        }
        if (previous < open) return Stage::Windup;
        return previous < close ? Stage::Active : Stage::Recovery;
    }

    Plan decide(const Rules& r, double now, double distance, double facing, bool visible) const {
        if (!r.valid() || !std::isfinite(now) || now < 0 || running ||
            !std::isfinite(distance) || distance < 0 || distance > r.acquire ||
            !std::isfinite(facing) || stage(now) == Stage::Stagger) return Plan::Wait;
        if (!visible || distance > r.commit) return Plan::Pursue;
        if (distance < r.crowd && now < ready_at) return Plan::Separate;
        if (now < ready_at || facing < r.facing) return Plan::Face;
        return Plan::Strike;
    }

    // Commit only after playback succeeds. Never reset a swing on a repeat request.
    bool begin(double now, double a, double b) {
        if (running || !std::isfinite(now) || now < ready_at ||
            !(0 < a && a < b && b < 1)) return false;
        ++serial;
        running = true;
        spent = stunned = false;
        previous = 0;
        open = a;
        close = b;
        return true;
    }

    bool accept(std::uint64_t id, double sample, double distance, double limit,
                bool intersects, bool clear) {
        if (!running || spent || id != serial || !intersects || !clear ||
            !(sample >= open && sample < close) ||
            !(distance >= 0 && distance <= limit && limit > 0 && limit <= 10000)) return false;
        spent = true;
        return true;
    }

    void finish(const Rules& r, double now, bool perfect) {
        if (!running) return;
        running = false;
        stunned = perfect;
        ready_at = now + (perfect ? r.stagger : r.cooldown);
    }
};
} // namespace larpsouls::enemy
