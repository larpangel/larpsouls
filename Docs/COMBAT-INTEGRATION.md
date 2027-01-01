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
