#include "CombatLab/ParryRules.h"
#include <cstdio>
#include <cstdlib>

using namespace larpsouls::combat;

static int checks = 0;
static void check(bool ok, int line) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "Parry failure at line %d\n", line);
        std::exit(EXIT_FAILURE);
    }
}
#define CHECK(expr) check((expr), __LINE__)

static void routing() {
    ChargeInput input;
    Timeline clock;
    ParrySession session;
    const ParryGate free_gate{true, false, false, false};
    const ParryRules rules{};
    const auto left = MouseButton::Left;
    const auto right = MouseButton::Right;
    CHECK(!input.edge(right, true, 0));
    const auto chord = input.edge(left, true, 0);
    CHECK(chord && chord->kind == MouseIntent::ChargeStarted);
    CHECK(!session.start(*chord, rules, free_gate, clock));
    const auto release = input.edge(right, false, 400);
    CHECK(release && release->kind == MouseIntent::SkillReleased);
    CHECK(!input.edge(left, false, 401));
    CHECK(clock.advance(402));
    const auto normal = input.edge(left, true, 402);
    CHECK(normal && normal->kind == MouseIntent::NormalAttack);
    CHECK(!session.start(*normal, rules, free_gate, clock));
    CHECK(!input.edge(right, true, 403));
    CHECK(!input.edge(left, false, 404));
    CHECK(!input.edge(right, false, 405));
    CHECK(!input.edge(right, true, 410));
    input.cancel(420);
    CHECK(!input.edge(right, false, 430));
    CHECK(!input.edge(right, true, 440));
    CHECK(!input.edge(right, false, 691)); // one ms too long
    CHECK(!input.edge(right, true, 700));
    const auto tap = input.edge(right, false, 950);
    CHECK(clock.advance(548));
    CHECK(tap && session.start(*tap, rules, free_gate, clock));
    CHECK(session.busy(clock));
    CHECK(clock.stamina() == stamina_points(90));
}

static void windows() {
    // Exercise every offset, including a skipped active window and exact edges.
    for (int offset = 0; offset <= 501; ++offset) {
        Timeline clock;
        ParrySession session;
        const ParryGate gate{true, false, false, false};
        ParryRules rules{60, 140, 300, stamina_points(10)};
        const Intent tap{MouseIntent::ParryRequested, 0};
        CHECK(session.start(tap, rules, gate, clock));
        rules.active_ms = 1; // editing the preset cannot shorten an in-flight parry
        CHECK(!session.start(tap, rules, gate, clock));
        CHECK(clock.stamina() == stamina_points(90));
        CHECK(clock.advance(offset));
        const auto expected = offset < 60 ? ParryPhase::Startup :
            offset < 200 ? ParryPhase::Active :
            offset < 500 ? ParryPhase::Recovery : ParryPhase::Ready;
        CHECK(session.phase(clock) == expected);
        CHECK(session.busy(clock) == (offset < 500));
        ParryContact hit{offset, 1, true, true, true, true};
        CHECK(session.consume(hit, gate, clock) == (offset >= 60 && offset < 200));
        CHECK(!session.consume(hit, gate, clock));
        hit.attacker = 2;
        CHECK(!session.consume(hit, gate, clock));
        CHECK(session.busy(clock) == (offset < 500));
        CHECK(clock.advance(600 - offset));
        CHECK(!session.busy(clock));
        CHECK(!session.start(tap, rules, gate, clock)); // stale intent
    }
}

static void contacts() {
    Timeline clock;
    ParrySession session;
    const ParryGate gate{true, false, false, false};
    const Intent tap{MouseIntent::ParryRequested, 0};
    const ParryRules rules{0, 50, 100, 0};
    CHECK(session.start(tap, rules, gate, clock));
    CHECK(!session.consume({}, gate, clock));
    for (int mask = 0; mask < 32; ++mask) {
        const ParryContact hit{0, static_cast<EntityId>(mask & 1),
            bool(mask & 2), bool(mask & 4), bool(mask & 8), bool(mask & 16)};
        CHECK(session.consume(hit, gate, clock) == (mask == 31));
    }
    CHECK(session.phase(clock) == ParryPhase::Recovery);
    CHECK(clock.advance(149));
    CHECK(session.busy(clock));
    CHECK(clock.advance(1));
    CHECK(!session.busy(clock));
    CHECK(session.start({MouseIntent::ParryRequested, 150}, rules, gate, clock));
    CHECK(!session.consume({149, 1, true, true, true, true}, gate, clock));
    CHECK(!session.consume({151, 1, true, true, true, true}, gate, clock));
    CHECK(session.consume({150, 1, true, true, true, true}, gate, clock));
}

static void guards() {
    Timeline clock;
    ParrySession session;
    const Intent tap{MouseIntent::ParryRequested, 0};
    const ParryGate gate{true, false, false, false};
    const ParryRules rules{10, 20, 30, stamina_points(100)};
    CHECK(!session.start(tap, rules, {}, clock));
    CHECK(!session.start(tap, rules, {true,true,false,false}, clock));
    CHECK(!session.start(tap, rules, {true,false,true,false}, clock));
    CHECK(!session.start(tap, rules, {true,false,false,true}, clock));
    CHECK(!session.start(tap, {-1,1,1,1}, gate, clock));
    CHECK(!session.start(tap, {1,0,1,1}, gate, clock));
    CHECK(!session.start(tap, {1,1,-1,1}, gate, clock));
    CHECK(!session.start(tap, {1,1,1,-1}, gate, clock));
    CHECK(!session.start(tap, {1,10001,1,1}, gate, clock));
    CHECK(!session.start(tap, {1,1,1,stamina_points(101)}, gate, clock));
    CHECK(clock.stamina() == stamina_points(100));
    CHECK(session.start(tap, rules, gate, clock));
    CHECK(clock.stamina() == 0);
    CHECK(clock.advance(10));
    CHECK(!session.consume({10,1,true,true,true,true}, {}, clock));
    CHECK(session.phase(clock) == ParryPhase::Recovery);
    session.reset();
    CHECK(!session.busy(clock));
    CHECK(clock.stamina() == 0);
    CHECK(!session.start({MouseIntent::ParryRequested,10}, rules, gate, clock));
    Timeline skill;
    CHECK(skill.request(Technique{}) == RequestResult::Started);
    CHECK(!session.start(tap, {0,10,0,0}, gate, skill));
}

static void interruptions() {
    for (int offset = 0; offset < 60; ++offset) {
        Timeline clock;
        ParrySession session;
        const ParryGate gate{true, false, false, false};
        const ParryRules rules{10, 20, 30, stamina_points(10)};
        CHECK(session.start({MouseIntent::ParryRequested,0}, rules, gate, clock));
        CHECK(clock.advance(offset));
        session.interrupt();
        session.interrupt();
        CHECK(session.phase(clock) == ParryPhase::Recovery);
        CHECK(!session.consume({offset,1,true,true,true,true}, gate, clock));
        CHECK(clock.stamina() == stamina_points(90));
        CHECK(clock.advance(59 - offset));
        CHECK(session.busy(clock));
        CHECK(clock.advance(1));
        CHECK(session.start({MouseIntent::ParryRequested,60}, rules, gate, clock));
    }
}

int main() {
    routing();
    windows();
    contacts();
    guards();
    interruptions();
    std::printf("Parry rules: %d checks passed\n", checks);
    return 0;
}
