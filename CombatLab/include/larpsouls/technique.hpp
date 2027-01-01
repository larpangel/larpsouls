#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>

namespace larpsouls::combat {

// Integral milliseconds and milli-stamina make the timeline deterministic
// across simulation update sizes. All design values are provisional.
using Millis = std::int64_t;
using Stamina = std::int64_t;
using EntityId = std::uint64_t;
constexpr Stamina stamina_points(int points) noexcept {
    return static_cast<Stamina>(points) * 1000;
}

enum class Phase { Ready, Windup, Active, Recovery };
enum class EventKind { Started, ActiveOpened, ActiveClosed, Finished,
                       Buffered, BufferExpired, BufferRejected, Cancelled };
enum class RequestResult { Started, Buffered, Busy, Invalid, Exhausted };
struct Event {
    Millis at;
    EventKind kind;
    std::uint64_t action;
};

struct Technique {
    // Choose these through playtests; no fixed Souls-style timings.
    Millis windup_ms = 280;
    Millis active_ms = 100;
    Millis recovery_ms = 330;
    Stamina cost = stamina_points(18);
    Millis buffer_window_ms = 0; // opt in; intentionally disabled by default
};

struct Rules {
    Stamina capacity = stamina_points(100);
    // 20 milli-stamina/ms = 20 full points per second.
    Stamina regen_per_ms = 20;
    Millis regen_delay_ms = 300;
};

inline bool valid(const Technique& t) noexcept {
    // Durations must create distinct phases; cap pathological/untrusted values.
    return t.windup_ms > 0 && t.windup_ms <= 10000 &&
           t.active_ms > 0 && t.active_ms <= 10000 &&
           t.recovery_ms > 0 && t.recovery_ms <= 10000 &&
           t.buffer_window_ms >= 0 && t.buffer_window_ms <= t.recovery_ms &&
           t.cost >= 0 && t.cost <= stamina_points(10000);
}
inline bool valid(const Rules& r) noexcept {
    return r.capacity > 0 && r.capacity <= stamina_points(10000) &&
           r.regen_per_ms >= 0 && r.regen_per_ms <= stamina_points(10000) &&
           r.regen_delay_ms >= 0 && r.regen_delay_ms <= 10000;
}

class Timeline {
public:
    explicit Timeline(Rules rules = {}) : configured_(valid(rules)),
                                       rules_(rules),
                                       stamina_(configured_ ? rules.capacity : 0) {}

    bool configured() const noexcept { return configured_; }
    Phase phase() const noexcept { return phase_; }
    Millis now() const noexcept { return now_; }
    Millis phase_remaining() const noexcept { return remaining_; }
    Stamina stamina() const noexcept { return stamina_; }
    std::uint64_t action() const noexcept { return action_; }
    bool buffer_pending() const noexcept { return pending_.has_value(); }

    // Future mobility adapter uses the same pool, never a second stamina bar.
    // External spending is only accepted when no technique is in progress.
    bool try_spend_external(Stamina amount) noexcept {
        if(!configured_||phase_!=Phase::Ready||amount<0||amount>stamina_)return false;
        stamina_-=amount;
        if(amount>0)regen_after_=now_+rules_.regen_delay_ms;
        return true;
    }
    void set_regeneration_suspended(bool suspended) noexcept { regen_suspended_=suspended; }

    // Input during the final configurable part of recovery may buffer ONE
    // technique. The current action's buffer window controls its own recovery.
    // Subsequent presses are rejected rather than silently replacing the queue.
    RequestResult request(const Technique& t) {
        if (!configured_ || !valid(t) || t.cost > rules_.capacity) return RequestResult::Invalid;
        if (phase_ == Phase::Ready) {
            if (stamina_ < t.cost) return RequestResult::Exhausted;
            start(t);
            return RequestResult::Started;
        }
        if (phase_ == Phase::Recovery && current_.buffer_window_ms > 0 &&
            remaining_ <= current_.buffer_window_ms && !pending_) {
            pending_ = t;
            emit(EventKind::Buffered);
            return RequestResult::Buffered;
        }
        return RequestResult::Busy;
    }

    // For the Unreal adapter: hit tracing must call this only when a valid
    // gameplay target has actually been intersected. No damage calculation or
    // real collision shape is part of this isolated timeline.
    bool accept_hit(EntityId target) {
        if (phase_ != Phase::Active || target == 0) return false;
        return hits_.insert(target).second;
    }

    // An external interrupt cancels future hit windows and buffered input.
    // No automatic stamina refund or invulnerability is implied.
    bool cancel() {
        if (phase_ == Phase::Ready) return false;
        if (phase_ == Phase::Active) emit(EventKind::ActiveClosed);
        if (pending_) emit(EventKind::BufferExpired);
        pending_.reset();
        hits_.clear();
        phase_ = Phase::Ready;
        remaining_ = 0;
        emit(EventKind::Cancelled);
        return true;
    }

    // Tick with elapsed milliseconds. Consume every crossed boundary, not
    // merely one state per frame. Negative and too-large input is rejected.
    bool advance(Millis delta) {
        if (!configured_ || delta < 0 || delta > 60000 ||
            now_ > std::numeric_limits<Millis>::max() - delta - 10000) return false;
        while (delta > 0) {
            if (phase_ == Phase::Ready) {
                regenerate(delta);
                now_ += delta;
                break;
            }
            const Millis step = std::min(delta, remaining_);
            remaining_ -= step;
            now_ += step;
            delta -= step;
            if (remaining_ == 0) transition();
        }
        return true;
    }

    std::vector<Event> take_events() {
        auto out = std::move(events_);
        events_.clear();
        return out;
    }

private:
    void emit(EventKind e) { events_.push_back(Event{now_, e, action_}); }
    void start(const Technique& t) {
        current_ = t;
        stamina_ -= t.cost;
        ++action_;
        hits_.clear();
        regen_after_ = now_ + rules_.regen_delay_ms;
        phase_ = Phase::Windup;
        remaining_ = t.windup_ms;
        emit(EventKind::Started);
    }
    void transition() {
        switch (phase_) {
            case Phase::Windup:
                phase_ = Phase::Active;
                remaining_ = current_.active_ms;
                emit(EventKind::ActiveOpened);
                break;
            case Phase::Active:
                emit(EventKind::ActiveClosed);
                phase_ = Phase::Recovery;
                remaining_ = current_.recovery_ms;
                break;
            case Phase::Recovery:
                phase_ = Phase::Ready;
                emit(EventKind::Finished);
                hits_.clear();
                if (pending_) {
                    const auto next = *pending_;
                    pending_.reset();
                    if (stamina_ >= next.cost) start(next);
                    else emit(EventKind::BufferRejected);
                }
                break;
            case Phase::Ready: break;
        }
    }
    void regenerate(Millis delta) {
        const auto start_at = std::max(now_, regen_after_);
        const auto end_at = now_ + delta;
        if (regen_suspended_ || end_at <= start_at || rules_.regen_per_ms == 0) return;
        const auto regen = (end_at - start_at) * rules_.regen_per_ms;
        stamina_ = std::min(rules_.capacity, stamina_ + regen);
    }

    bool configured_;
    bool regen_suspended_ = false;
    Rules rules_;
    Stamina stamina_;
    Phase phase_ = Phase::Ready;
    Technique current_{};
    Millis now_ = 0;
    Millis remaining_ = 0;
    Millis regen_after_ = 0;
    std::uint64_t action_ = 0;
    std::optional<Technique> pending_;
    std::unordered_set<EntityId> hits_;
    std::vector<Event> events_;
};

} // namespace larpsouls::combat
