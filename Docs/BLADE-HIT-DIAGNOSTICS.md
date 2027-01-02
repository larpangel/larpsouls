# Blade hit diagnostics (v6)

This is an opt-in standalone arena diagnostic, not a collision rebalance.
It leaves the active-window timings, blade geometry/radius, interpolation,
query mask, collision filters, obstruction trace channels and damage logic
unchanged. No source or binary animation assets are changed.

```text
ls.BladeDiagnostics 0  # off (default)
ls.BladeDiagnostics 1  # per-swing logs and nearby target audit on zero dispatch
ls.BladeDiagnostics 2  # logs plus debug capsules and colors
ls.BladeDiagnostics 3  # mode 2 plus capped read-only broad-object probe
```

Set in the game console and perform the next swing. The setting is captured
at the start of each accepted montage. In development, standalone/local
gameplay only, not shipping/test builds. Reset to 0 after diagnosis and
use mode 1 when comparing actual performance; rendering/debug probes can
add overhead and distort timing. Existing game logs are unchanged.

## Reading the display

Each drawn capsule represents the actual sphere-sweep geometry (base-tip
segment expanded by sweep radius) at one sampled time:

- **Gray:** observed closed pose (drawn for reference, no collision query).
- **Cyan:** queried open pose, no gameplay candidate returned.
- **Yellow:** candidates returned but rejected, no damage dispatched.
- **Red:** at least one candidate vetoed by the body/grip obstruction test.
- **Green:** at least one damage dispatch accepted (takes precedence over red).
- **Purple:** repeated pose timestamp, discontinuity, or sample-budget skip.
  No gameplay query from that pose.

The capsules are transient (1.5 s) and capped at 160 per swing, so late
samples may be omitted in a dense visualization; the counts include all
processed samples. Interpolated rigid world transforms, not exact
sub-frame skeletal poses; the target collision shape is queried in the
current world frame, not historical target transforms.

## Reading the log

Filter `Saved/Logs/Larpsouls.log` for `LSBladeDiag:`. One summary each
instrumented swing gives clip path, stop reason, duration, normalized
requested/observed active window, total clipped vs actually queried time,
last montage position, frame delta min/max, valid poses, repeated/invalid/
skipped frames, largest translation/rotation bounds and sample counts.
Candidate counts count *raw hit results*, including multiple components
and repeated samples; unique candidate actor count is separate. Empty
samples mean the actual gameplay query returned no hit results. Counts of
invalid/self/dedup/unknown class/missing HP/dead/body obstruction/grip
obstruction/failed dispatch/accepted are explicit.

A bounded example per rejection reason shows target/class/component,
numeric object and collision-enabled enums, profile, normalized position,
montage seconds, frame delta, initial penetration, selected hit point,
raw impact/location, and blocker actor/component/channel if applicable.
Up to eight accepted target example lines additionally show dispatched
damage and readable currenthp before/after. A successful ProcessEvent is
not proof that gameplay reduced HP: check these values and the actual
box/enemy. No damage is inferred when currenthp is unreadable or the
actor is destroyed. Existing hit logs still show all accepted dispatches.

If no successful dispatch occurs, a bounded nearby inventory (up to six
expected/name-matching actors within 350 cm of the pawn at swing end,
four primitive components each) reports their real class, HP, component
object types, collision-enabled modes, profile names and current bounds.
This is an inspection, not a claim that any listed actor intersected
the blade. Mode 3 performs the exact empty-sample sphere sweep against
all queryable object types on at most 32 empty samples per swing. These
probe hits are NEVER fed into dispatch, and `probeExcluded` counts a
hit with an object type outside Pawn/WorldDynamic/PhysicsBody, whereas
`probeOther` denotes a returned included type on the diagnostic pass.
A query-disabled actor will not appear even in a broad query; check
nearby inventory. Mode 3 does not probe nonempty gameplay samples.

## Concrete hypotheses, not confirmed bugs

- A target component may be WorldStatic/custom, disabled or configured
  without query collision. Normal gameplay object query excludes object
  types other than Pawn/WorldDynamic/PhysicsBody. An excluded object in
  a mode-3 probe is direct evidence about that component and sample.
- Class gate accepts exact inherited names `BP_CombatEnemy_C` and
  `BP_Combat_DamageableBox_C`; a renamed/replaced box with no such ancestor
  is rejected despite physical overlap. Missing/nonpositive `currenthp`
  also fails closed. Inspect target/class/HP results.
- Initial overlap contact is currently `Hit.Location`, otherwise
  `Hit.ImpactPoint`. These may differ; the line to the chosen point may
  be vetoed or an impact location may be inaccurate. Inspect both raw
  points and blocker report before changing the contact calculation.
- Both body-to-grip and grip-to-selected-point paths can be vetoed by the
  Visibility or Pawn channel. A nearby invisible obstacle could reject
  a visually plausible candidate. The report names the actual first
  blocker and channel; do not remove safeguards based on appearance alone.
- The blade may visually graze without intersecting the capsule during
  the active window; conversely target movement between world frames is
  not reconstructed. Compare closed/open capsule colors with the specific
  animation, not the trail effect. A discontinuity or subdivision budget
  skip is recorded separately from an empty collision query.

## Verification plan (not yet executed in Unreal)

1. Compile source-only and launch the actual standalone arena. With mode 0,
   no `LSBladeDiag:` lines or debug capsules should appear.
2. Set mode 2, strike a single stationary damageable box at close/edge/miss
   positions from FPP/TPP, then sprint/strafe/backward and turn. Inspect
   actual sampled volumes, summary and observed HP. Use 30 and 60 FPS,
   then mode 1 for performance-neutral comparison.
3. Repeat full charged slash, several cuttable targets, targets behind
   scenery, windup/recovery-only contacts. Confirm each legitimate target
   loses the intended HP once, blocked targets stay intact, and cancel/
   focus flush yields no subsequent damage. Check reason counts rather
   than assuming red/yellow means a geometry bug.
4. For an empty query around known boxes use mode 3. Compare the broad
   query to component object/channel and bounds inventory; confirm no
   probe-only target is damaged. Reset mode 0 to disable diagnostics.

Native UE compilation and real gameplay acceptance remain pending in
this source handoff. Diagnostics are UE-only; no portable algorithm has
been altered. Source comparison preserves the gameplay sweep inputs,
active clipping, radius, damage values and ordered obstruction channels.
