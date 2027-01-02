# Moving blade collision (v5 source handoff)

## What changed

The old arena loop incremented its own swing timer (normal) or checked the
technique's current phase flag (charged), discarded its previous blade
transform whenever inactive, and swept straight per-point chords from the
previous through current attached-component transform. At low FPS a frame
could cross the opening/closing edge and lose that portion of the swing.
Chords could undercut a rotating blade, and a wall trace from the current
grip could veto a valid historical strike while moving.

The replacement keeps the actual previous socket-derived world transform
and its montage position, including inactive frames. It samples after actor
ticks via `FWorldDelegates::OnWorldPostActorTick`. During the accepted montage
only, force bone evaluation despite visibility and disable update-rate
optimization; restore those settings on all normal/interrupt detach paths.
The bridge reads `Sword relative transform * evaluated hand socket world
transform`, so the sampling geometry follows the rendered weapon in both
camera modes, not the controller aim or an artificial damage cone.

Clip each pair of monotonic normalized animation times to its active window,
then interpolate **only** the overlap (world translation/scale linear;
rotation spherical). Adaptive subdivisions bound the maximum movement of
any blade point to half the configured sweep radius. At each subdivision,
sweep a sphere from the blade base to tip, including initial overlaps. This
samples a full capsule along the blade at each interpolated pose instead of
straight chords between sparse points. Per-montage actor deduplication
remains authoritative; the physical scenery veto tests from the matching
historical body/grip to contact, checking both pawn- and visibility-blocking
geometry. Ignore the known combat target classes in the obstruction queries
so other cuttable enemies/boxes cannot occlude a real wall. Damage type,
damage amounts, accepted charge cost, mobility and normal/charged effects
are unchanged.

## Animation integration contract

- Keep the player weapon attached to the evaluated `HandSocket`, with a
  single world-space rendered blade in FPP and TPP. The blade collision
  sampler does not depend on clip names or a particular skeleton pose.
- Configure `BladeBaseLocal`, `BladeTipLocal` and `BladeSweepRadius` in Sword
  Visual settings whenever replacing the model. Defaults are the test
  mesh's 13–90 cm local Z extent and 5 cm sweep radius.
- Normal window defaults to normalized montage position .34–.61 (unchanged
  from v4). Tune explicit `NormalActiveOpen` / `NormalActiveClose` to the
  v5 clip's contact frames. For charged skills the accepted tuning's
  WindupMS / (SkillSwingSeconds × 1000) through (WindupMS + ActiveMS) /
  (SkillSwingSeconds × 1000) is captured when the montage starts. Defaults
  remain .28–.38 seconds in a .71-second skill.
- A skill only starts through `SkillAccepted` after the shared clock accepts
  and charges the technique. The bridge's one-swing hit set, not the
  discrete `RegisterValidatedHit` phase snapshot, approves the already
  clipped interval; a frame ending in recovery can still contain a valid
  hit. `TechniqueBoundary(Cancelled)` stops an interrupted skill immediately.
  The ordinary timeline API is unchanged for other adapters. No hits are
  emitted for skipped, paused, restarted or reversed pose timestamps.
- Keep an actual single, non-looping attack montage and preserve the
  acceptance/cancel/stop lifecycle; the sampler needs a valid, monotonically
  advancing montage position. If the v5 design replaces montage playback
  with a different animation driver, supply equivalent normalized action
  timestamps and a cancellation signal before reusing the sampler.
- Trail color/material/lifetime and glow are unchanged. Trail endpoints are
  clipped to the same active interval and diagnostics now explicitly report
  clipped/interpolated blade-path samples. The trail is not the collision mesh.

## Bounds and limitations

This is **interpolation between evaluated world poses**, not exact
sub-frame skeletal animation reconstruction, rollback, or simulation of
target motion in the past. Query targets and obstacles are at the current
world frame. Very fast moving targets, tight grazing contacts and nonlinear
bone motion between rendered samples still require real Unreal playtesting.
Do not extrapolate before or after the active interval. Reject discontinuities
over .125 s, 150 cm actor motion, 120 degrees blade rotation or more than
96 temporal subdivisions; these are fail-closed hitch/teleport limits,
not a wider hitbox. Character movement, sprint penalty, attack-facing
rotation, normal inputs, charge/parry and damage formula are otherwise
unchanged. Performance should be checked on the laptop, particularly at
30 FPS and radius tuning below the default.

## Portable validation

Run from repository root:

    sh CombatLab/run-blade-sweep-tests.sh

Native C++17 test passed 174,741 assertions, simulating actual helper code
for 30/60/120/144 FPS with ten frame offsets, alternating frame jitter,
stationary/300/750/-350 cm/s translation and fast normal/skill rotation.
The fixture checks exact active interval coverage, both boundaries crossed
in one frame, full-blade centerline target coverage, separated pre/post
window targets not hit, invalid/rewound/paused timestamps, 64 cm movement
subdivision, and hitch/teleport/query-budget bounds.

**Unreal build and real gameplay are unverified in this source handoff.**
After baking/compiling v5, use the live combat arena to perform:
- identical planted, sprinting, strafing, backward, and turning strikes at
  30 and 60 FPS (also 120 if available); repeat in FPP/TPP;
- a target near each active edge, a target touched only in windup/recovery,
  two or more cuttable boxes in one swing, a wall between body/grip and
  target, and a wall crossed by the blade near its tip;
- both normal and fully charged skill; confirm 1/2 damage respectively,
  at most one damage call per target/swing, no damage during cancellation,
  no ghost damage after a pause/teleport, and normal behavior after reset;
- log hit and sampled blade-span measurements and watch the live blade
  trail. Verify movement controls and charge glow still behave as before.
