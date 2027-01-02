# Independent QA — active phase and distinct steel feedback

Checked 2027-01-02 22:08 China time. Exact experimental commit `f58630f0096c07d46efa5ada7f6b4c35050fc2be`; AliceGPT original `d0114cdfda5fb8e63e63d30d5372d3207f499996` unchanged. Stable checkpoint and assets untouched. This scheduled pass used isolated cloud scratch, no laptop changes.

## Results

- Exact Git blob hashes verified for 10 headers/test source files. GCC C++17 `-O2 -Wall -Wextra -Werror`: adaptive guard and animation timing suites passed (including 100,000 new phase gate cases, 203,170 phase-clock checks, 100,000 durations, 100,000 interpolation partitions, 100,000 refinement gates, and 18,600 trace cadence checks).
- Independent retimed-phase sweep: 200,000 randomized cases, seed `0xF58630F`, authored opening uniformly .045–.345, closing = opening + .06–.34, elapsed normalized uniform 0–1, duration .7–1.65 seconds. Construct PhaseClock, call phase(t), assert guard_swing_started(p,open,close) iff t in [.20,.62]. For each case, begin a fresh timed defense (60–400ms window, press less than .9 window before sampled contact). Actual passed: 39,920 windup denied, 84,146 active eligible, 75,934 recovery denied. Six explicitly malformed phase bounds/NaN cases rejected. Eligibility is not a native contact or parry-success rate.
- Code review: early forecasting remains presentation-only, player guard measured sampling clips to authored active interval, and consumption independently verifies phase. Mutual steel still supports early committed contact; held guards also lose early intercepts. No changes to the A-only high diagonal candidate branch in this revision.
- Scope score: **100/100 phase gate correctness** (sampled classification), prior broad combat QA 88/100 provisional unchanged. Visual/audible feel not scored in cloud; native compilation and user playtest are separate.

## Severity-ranked findings

| Severity | Finding | Confidence / next step |
| --- | --- | --- |
| Critical | None demonstrated | Narrow test scope |
| High | Previous windup-perfect exposure closed by strict phase gate | High source/portable confidence; confirm actual timing in native traces |
| Medium | Earlier ordinary held blocks were also removed, not only premature perfect parries | High source confidence; measure A/B guard rates against matched old sessions before changing; consider separate regular/perfect policy only if player reports regression |
| Low | Gold/violet HUD feedback labels confirmed steel, not independent simultaneous body damage; separate mutual damage without steel is not explicitly detected | High source confidence; no duplicate feedback for a single contact pair |
| Very low | Audio cues are distinct fixed clip/pitch variants, not fresh authored samples | Source verified; perceptual playtest needed |

## Reproduction
```cpp
// repeat 200000 times with std::mt19937_64 seed 0xF58630F
animation::PhaseClock clock{open, close};
const auto phase = clock.phase(t);
assert(adaptive_guard::guard_swing_started(phase,open,close)
       == (t>=.20 && t<=.62));
```
Native UE visual, contact/animation alignment and audio perceptual testing cannot be verified from this cloud QA run. No changes to implementation or game assets.
