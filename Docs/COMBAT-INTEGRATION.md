# Small original technique: integration contract

Goal: preserve Angel's creative control and compare one skill in the working Combat arena. Do not turn the whole game into a Souls clone, add a custom model, or replace the template systems just to try one move.

## Bring-up order

1. Upgrade the supported Visual Studio toolchain on the laptop only when invited; validate and activate the existing optional Camera Lab. Play the same template fight in both views. Angel selects the preferred default (and whether the other view is worth retaining).
2. Copy the proven standalone CombatLab headers into a small optional runtime module. Do not enable until UE compilation and one local gameplay smoke test pass. Expose selected `Technique` and `Rules` values as editor-editable USTRUCT/DataAsset fields, including a visible "no input buffer" option. The Unreal adapter should use the same shared timeline code rather than reimplementing timing in Blueprint and C++ separately.
3. Connect one new input action to a technique in a separate prototype map or component; leave stock attack untouched. Convert frame DeltaSeconds to integral elapsed milliseconds with an accumulated fractional remainder. Reject invalid configurations before enabling the move.
4. Consume phase transition events in timestamp order. Begin a material-instance blade glow on Started; end it at ActiveClosed or Cancelled. Use original, placeholder effects. Perform physical sweeps only while the current phase is Active and only against allowed targets. If a frame skips the whole active window, do not apply retroactive damage. Pass valid target identity to `accept_hit` before any damage. Never extend a missed hit window to compensate for a slow frame.
5. Read stamina from the shared model and bind to a tiny editable health/stamina display. Do not replace existing template health/damage system in this first pass. Investigate UI placement and legibility as separate tasks.
6. Cancel during death, possession loss and level exit. Drain events once per update; remove all visual/collision state on cancellation, active close and completion. No invulnerability, damage scaling, animation cancel rules, lock-on behavior or full combo system are assumed.

## Design review: same enemy, same arena, same camera

- Try Swift vs Measured vs Heavy presets with the same existing placeholder weapon and enemy.
- Compare time to react, readability of glow, commitment of recovery, and ability to recover/retreat after a miss. Stamina is optional; Angel can decide whether it should constrain the game at all.
- Record a single simple qualitative choice and tune the CSV/asset instead of building 20 skills.
- Only after camera choice and technique feel are established, experiment with a dodge concept. Explore evasive repositioning, guard/parry, or other original defensive mechanics without assuming Souls rolls and invulnerability frames are the answer.

## Validation boundary

The cloud run tests the integral timeline and CSV parser, not Unreal compilation or the real combat experience. Check actual rendering on the laptop and preserve its low-memory profile. Source-only commits contain no third-party art or engine packages; the real project and LFS binaries remain local until approved, cost-safe synchronization.

## Angel's chosen input experiment (1 Jan 2027)

- Hold right first (or press both in the same sampled instant; deliver the right edge first), then hold left to begin charging the glowing sword skill. Release either button at or after the minimum duration to request execution. Initial experiment: minimum 350 ms, full 1200 ms. Charge is capped at full, waits for release, and does not apply damage itself. Too-early release cancels; no second cast from the other key's release. Hold duration, left-release-only alternative and parry tap limit are editable.
- LMB first fires the ordinary attack immediately; later RMB in that same hold does not retroactively turn it into a second skill. This deliberately avoids a left-click delay. We should playtest whether right-first is intuitive before changing it.
- Right-click alone tentatively requests a parry on release after a short tap (250 ms initial maximum), because a press cannot know whether it will become a charge chord. This is a design option, not confirmed parry timing or an invulnerability window. A chord suppresses parry, including on cancellation. If parry-on-press feels necessary, design a mutually exclusive game state before changing the router.
- Ctrl toggles sprint, Shift requests evade/roll, Q requests lock-on, V toggles view, Escape opens/closes settings; crouch still undecided. Do not modify combat maps until existing key conflicts are checked.
- The new pure C++ ChargeInput router validates edge order, ignores repeats, rejects backwards timestamps, cancels on explicit interruption and requires release/reset before rearming. It emits an intent, not executed damage, parries, stamina deductions, or movement. Gate the intent against the real timeline/valid player state, charge stamina only when skill execution is accepted, and flush held keys on focus/menu/death.
- `sh CombatLab/run-charge-tests.sh` passed 30 edge checks (minimum/full charge, both releases, early cancel, right tap, left-first, focus reset, duplicate/invalid edge protection). Unreal adapter and actual player feel still untested.

## Lock-on & repositioning (cloud prototype)

Angel wants to move freely while locked. A Q toggle should select an eligible enemy in view, favoring center with an editable distance/angle weight. Initial acquire range 1000 Unreal units, 55-degree half-angle; retain range 1250. The selection model retains the same target when circling it (no hidden target switching based on camera angle), immediately marks it non-visible if occluded, allows 300 ms grace for momentary obstruction, then releases without automatically jumping to a different target. Do not apply steering, damage, or aim assist through walls: visibility is separate from the lock identity. Actual camera aiming and movement modes remain to be authored in Unreal.

Shift is an experimental evade/reposition intent: normalize camera-relative movement so the diagonal is not faster; if there is no direction, propose a backward step. Start with 220 units over 280 ms, 180 ms recovery, and 14 stamina points, solely as editable test values. Deny if airborne, grounded condition not satisfied, action state disallows repositioning, or insufficient shared stamina. No automatic invulnerability, teleport, clipping, or damage change. Real movement must use Unreal collision-aware swept movement/animation, cap displacement when blocked, and debit shared stamina once only if accepted. Aim for a responsive footwork mechanic; Angel will decide whether a roll, sidestep, or something else feels right.

Ctrl is a sprint **toggle**, not hold: fresh key press changes desired state, auto-repeat is ignored, and effective sprint only occurs while moving, grounded, permitted by the current action and with stamina available. Desired toggle can persist over an attack for the first experiment (actual sprint is suspended); clear on input flush/death/menu transition. No independent stamina pool is created. The adapter must use one authoritative stamina resource shared with technique timing.

`sh CombatLab/run-movement-tests.sh` checks target selection/retention, visibility, duplicate or missing actors, manual unlock, no automatic reacquisition, sprint toggles/repeats/gates, evade normalization/eligibility, plus 1,000 random direction and selection-order comparisons. These are cloud-tested intent algorithms, not Unreal targeting or movement behavior. Q/Ctrl/Shift are still proposed mappings, not active until the game adapter is tested.

## Optional native bridge prepared (source only)

`Plugins/LarpsoulsCombatLab` now contains an Unreal-facing actor component candidate, with the portable CombatLab headers included directly. It is disabled by default; no template Blueprint or project descriptor was edited. Once a supported compiler is available, build this module, then attach its component to a **duplicate** of the template combat character for the experiment. Enable explicitly after setting editable tuning values, and route raw button edges from one mapping only (right edge first if same timestamp). Bind OnNormalAttackRequested to the existing normal attack, and bind skill acceptance and phase events to the blade material/animation test. Do not apply damage directly from charge strength: first validate target collision, then call RegisterValidatedHit; the adapter itself deals no damage. Use the shared mobility cost API only when the real movement action is accepted. Use Interrupt and ResetAfterInputFlush on menu/focus/death, and OnExperimentDisabled to clear visuals and traces.

The source component is not compiled or executed yet. The existing playable game is preserved. The standalone logic tests remain the evidence; Blueprint wiring, hit traces, movement and actual player feel are still required.

## Unified directional evade (source merge)

The independent directional dodge branch and this branch are reconciled by retaining its tested absolute dodge clock, collision-aware CharacterMovement root motion, and tuning concept inside the single Combat Lab actor component. The original standalone polling subsystem is intentionally not enabled or copied into the combined tree. Do not install both movement handlers. The first preset uses 350 cm / 250 ms / 350 ms recovery, 14 shared stamina. Alternate slower 220 cm / 280 ms / 180 ms values remain available simply by editing the fields. These are experiments, not final balance.

On the duplicate combat character, map an editable Enhanced Input action to Shift, route press and release to FeedEvadeEdge with the current movement axes (X right, Y forward) and the real game action permission (false for death, menu, hit-stun, normal attack, etc.). Neutral steps backwards relative to view yaw; movement uses one captured normalized direction and the engine's root-motion collision handling. No teleport, no invulnerability and no extra health or stamina state. Charge blocks evade; evade and recovery block new attack/parry/charge intents. A failed root-motion start spends nothing; collision during an accepted start may reduce traveled distance. Interrupt cancels motion but preserves original cooldown. Use IsEvadeBusy to gate the template's other actions and sprint; use IsEvadeActive for visual/animation state, and GetPhase for technique state only. Call Interrupt on hit-stun/death/menu/focus loss and ResetAfterInputFlush only after real key flush. Never reset stamina merely to clear input.

Validation after a supported UE build: test held and repeated Shift, WASD diagonals and neutral, facing and lock-on orbit, walls/stairs/ledges, short and long frames, failed starts, montages, simultaneous charge and evade, stamina display, cancellation, pause/resume, death/respawn and baseline controls with the component disabled. Use the same single Enhanced Input mapping; no global polling. Root-motion source registration, physical travel, collision, actual compilation and Blueprint wiring are not established by standalone tests.

See Docs/DODGE.md for the source handoff and reproducible merged tests.
