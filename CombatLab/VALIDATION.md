# Validation (2027-01-01 UTC)

- Cloud Linux, GCC, C++17: 1,055 checks passed with -Wall -Wextra -Wpedantic -Werror -O2.
- AddressSanitizer + UndefinedBehaviorSanitizer: 1,055 checks passed; leak detection disabled because LeakSanitizer reports the environment's ptrace limitation. No claim of a leak-sanitizer pass.
- Trace for Glasswake_Measured shows start 0 ms, active open 280 ms, active close 380 ms, recovered at 710 ms, 82/100 stamina.
- No user laptop access, Unreal launch/build, player test, external assets or paid service was used for this iteration. The Unreal camera candidate remains uncompiled and disabled; gameplay integration remains pending.

Subsequent cloud checks: 1,055 timeline checks, 30 charge-control edge checks, 2,037 target/movement checks (1,000 randomized direction/order pairs), including shared-stamina spend and regeneration gating. All passed with GCC C++17; the disabled Unreal-facing bridge remains uncompiled. No laptop access.

Combined scenario harness: 21 checks passed for Q targeting, Ctrl toggle, early chord cancellation without cost, full charge release, shared stamina, active-only hits, visibility loss, recovery and Shift evade intent, independent parry/normal input, and interruption cleanup. This proves the portable integration contract only; it does not execute the Unreal wrapper or actual gameplay.
Updated target/movement and combined scenario suites also passed AddressSanitizer and UndefinedBehaviorSanitizer (leak detection disabled due the previously documented environment limitation).

Dodge source reconciliation: reused the original 46 clock checks, moved the shared clock into CombatLab, tested 3,026 unified evade checks (1,000 randomized frame partitions), and updated the combined scenario to 24 checks. The separate root-motion polling plugin is not shipped in the merge; its movement concept is integrated into the single opt-in component. Root motion and Blueprint wiring are still uncompiled/untested in Unreal.
Unified evade also passed AddressSanitizer and UndefinedBehaviorSanitizer with leak detection disabled. All previous portable settings, charge, timeline, movement and combined tests reran successfully.
