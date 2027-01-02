# Blade bind fairness, disengage and arcade cut grades

Experimental follow-up to dc9e7a4; stable baseline and AliceGPT's original branch remain unchanged.

## Bind timing and escape
- Only distinct down edges count; a bout-wide cap of `1 + floor(duration/.085)` replaces the hard adjacent-edge debounce that produced frame-clock aliasing. A bounded one-frame late-delivery grace (captured in game time on entry, at most 75 ms) accepts at most one distinct grace press. AI counts are always capped at the nominal bout duration. This reconciles a final physical press delivered on the next frame; actual input edge coalescing in UE remains unverified.
- Fresh WASD/arrow/Shift input disengages immediately with no winner or automatic harm. A key held at the instant of binding must be released and pressed again; a new direction is also valid. Both poses release, player movement returns, bound opponent has 0.35 s recovery. Other unrelated valid attacks can still hit; there is no invulnerability.
- `ls.BladeBind 0` restores prior non-bind response; `ls.BindSeconds` and `ls.BindEnemyCPS` remain tunable.

## Damage grades
An already accepted character melee hit gets a symmetric arcade grade from the fraction of its accepted virtual blade segment lying within the target's game collision capsule plus a small quality-only band. The first accepted hit determines its grade; there is no accumulating damage through later poses. Graze to deep scale is smooth, 0.25–1.0× base damage. Graze <0.45, clean <0.85, deep >=0.85. Missing capsule geometry keeps original damage. Existing hit/phase/obstruction/dedup checks still authorize damage; the grade cannot extend range or mint new hits. Blocks multiply the graded hit, perfect parries still do zero, projectiles and non-character props/dummies retain original values. Both outgoing and incoming grade and multiplied damage appear on the HUD independent of F10. The damage number is the dispatched amount (not measured HP delta after any Blueprint modifiers).
`ls.CutDamageScale 0` restores original damage; grades still display with applied multiplier 1. This is a game abstraction, not literal injury depth.

## Verification
In isolated cloud GCC 14 C++17 strict build:
- 45,000 quantized comparisons (physical edges all delivered in order, 15–240 FPS, 5–14 CPS), zero winner/tie changes vs exact timestamps using per-frame grace. Does not prove UE event delivery or fairness under dropped/coalesced input.
- 262,144 initial-held/new-movement-key mask combinations, re-press and cancellation.
- 10,000 synthetic virtual capsule coverage cases, independent 2048-position dense reference, maximum coverage error 0.000465; grades and multiplier bounded, translation/endpoint-reversal invariant.
- Existing 136,500 deterministic contest cases and 17,920 cross-FPS/time-scale comparisons passed again.
- Unreal native compile, HUD, movement escape, actual slash damage and bind visuals remain unverified until player returns. No laptop access or run.
