# Sword v5 · absolute locomotion and action contract

Source baseline fcd2bd169220fb551cd464b916c87b76ec980147. This branch adds
only the generator, validator and this handoff. No selector is switched.

## What changes

V4 authored idle-relative deltas and played them in DefaultSlot over an unarmed
locomotion graph. The same delta lands differently on a raised running elbow.
V5 authors the entire grounded base and uses absolute upper-body actions.
Removing a montage now reveals a sword pose at every blend weight. MM_Idle
frame 0 supplies local rig calibration and static untouched joints only. No
unarmed cycle, punch montage, template motion samples or additive base play
under these sequences. Root stays constant. The weapon is still socket-driven.

The low outside carry has 84.5% extension and a downward blade. Shoulders are
solved explicitly, the off-hand swings independently, and elbow/knee axes follow
the limb bend plane. The right shoulder advances into the diagonal cut. Foot
targets share one phase, travel linearly in stance and arc back in swing.
The pelvis settles as needed for leg reach. No movement or damage is authored.

## Bake and inspect

1. In the repo root run `python Tools/Tests/Validate-SwordLocomotionV5.py --svg sword-v5.svg`.
   Omit the optional SVG for a file-free test. The sheet shows synthetic poses.
2. From a local UE 5.9 template checkout with the editor closed, use the same
   Python plugin and commandlet as v4. Substitute appropriate absolute paths.

```bat
UnrealEditor-Cmd.exe "<PROJECT>\Larpsouls.uproject" -run=pythonscript -script="<SOURCE>\Tools\Generate-SwordLocomotionV5.py" -nullrhi -unattended -nop4
```

3. Requires the local MM_Idle and SKM_Quinn_Simple paths from v4. Inspect
   output for 280 moving paths per cut, FK base/tip reports and 29 saves.
   Check rig compatibility and reload the compressed sequences. The bake
   refuses existing names and validates all poses before saving. If an editor
   save fails midway, use a fresh PREFIX and reselect the entire set. Keep
   binary output and the optional preview local.

## Asset manifest

Absolute UE **package** paths below. For soft object paths append a dot and
the final package name, e.g. `/Game/Larpsouls/Animations/SwordV5/LS_SW5_Idle.LS_SW5_Idle`.
All clips are non-additive, 60 Hz, N+1 samples for N intervals, in place.

| Package | Intervals | Playback |
|---|---:|---|
| /Game/Larpsouls/Animations/SwordV5/LS_SW5_Idle | 120 | loop 2 s |
| /Game/Larpsouls/Animations/SwordV5/LS_SW5_Draw | 14 | once 0.2333 s, carry to load |
| /Game/Larpsouls/Animations/SwordV5/LS_SW5_Charge | 30 | loop 0.5 s, static hold |
| /Game/Larpsouls/Animations/SwordV5/LS_SW5_Slash | 36 | once 0.60 s |
| /Game/Larpsouls/Animations/SwordV5/LS_SW5_Skill | 42 | once 0.70 s source, 0.71 s playback |

**Walk** · 60 intervals · 1.000 s loop at rate 1

```text
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_F
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_FR
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_R
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_BR
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_B
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_BL
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_L
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Walk_FL
```

**Run** · 42 intervals · 0.700 s loop at rate 1

```text
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_F
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_FR
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_R
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_BR
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_B
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_BL
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_L
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Run_FL
```

**Sprint** · 34 intervals · 0.5667 s loop at rate 1

```text
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_F
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_FR
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_R
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_BR
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_B
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_BL
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_L
/Game/Larpsouls/Animations/SwordV5/LS_SW5_Sprint_FL
```

## Drive the base

Use Animation Blueprint mode with the existing compatible skeleton. Supply
planar velocity, actor forward/right, grounded, equipped, sprint and charge
states, attack kind/time, evade direction/time and reaction priority from
the authoritative host. Cache values on the game thread. No new input polling.
Output pose only. Do not call PlayAnimation on the skeletal mesh.

- Compute forward and right speeds by dotting planar velocity against pawn
  axes, independent of camera and lock target. Heading is atan2(right,forward)
  in degrees. F 0, FR +45, R +90, BR +135, B ±180, BL −135, L −90, FL −45.
  The equivalent mesh vector is (−right,forward,0). Wrap B at the seam.
- Blend adjacent sector samples linearly by fractional angle. Crossfade
  old/new weights over about 60 ms on hard reversals without rotating through
  unrelated headings. Preserve input responsiveness and use measured travel.
  Initial idle hysteresis enters below 5 cm/s and exits above 10. Crossfade
  idle in 100 ms. Map walk/run by actual speed (trial 110 to 230 cm/s),
  then blend toward sprint over 100 ms while the accepted sprint flag is
  active and speed is above the walk band. Tune only pose weights.
- Maintain one normalized stride clock. Right contact at 0, left at 0.5.
  For each weighted clip use stride D = 1 / hypot(sin(heading)/49,
  cos(heading)/F) cm with F = 96, 130, 148 for walk, run, sprint. Use
  each sample's heading. Forward nominal speeds are 96, 185.7, 261.2 cm/s.
  For one clip rate = speed × loopSeconds / D. For blends use weighted
  strides projected onto current travel, normalized over locomotion weights.
  If projection collapses during reversal retain previous cadence briefly.
  Advance phase by dt × speed / effectiveStride modulo 1. Evaluate every
  sequence at phase × its own length, or use the equivalent sync group.
  Never restart at a sector boundary, attack, charge, sprint toggle or cancel.
  Freeze at rest, resume from the saved foot. Idle breathing runs separately.
- Lateral strides deliberately keep the feet apart. High speeds especially
  sprint strafes can demand excessive cadence. Start with a 2.4 cycles/s cap,
  inspect stance slip, then stride-warp or foot-lock if required. Do not slow
  gameplay to fit a clip. Reset locks at pivots, teleports and airborne entry.
  Disable template IK that reads static ik_foot or ik_hand targets. Rebuild
  targets from animated deform bones before enabling terrain correction.

## Layer and event order

1. Cache the absolute sword gait. Blend Draw then Charge on its upper body
   while charging. Draw starts on the existing chord acceptance. Hold Charge
   until release. On cancel blend back in 80 ms. On accepted skill retain
   the loaded pose below the attack through its 40 ms blend-in, then return
   the source to carry while covered. No extra eligibility or stamina logic.
2. Cache this ready pose. Feed a single **SwordUpper** slot in group
   **SwordActions** with Always Update Source Pose enabled. Blend that slot
   back onto the ready pose. Both charge and action layers use a full-weight
   branch starting at spine_01 inclusive, depth 1, Mesh Space Rotation Blend
   on. Include all spine descendants, clavicles, arms, twist bones, fingers,
   neck and head. Exclude root, pelvis, thighs, calves, feet, toes and
   root-level IK/weapon helpers. Lower-body translation stays live throughout.
   Never apply a second additive guard or a downstream unarmed upper pose.
3. Play the same Slash or Skill for planted and moving requests. Rate =
   clip length / authoritative swing duration. Blend in 40 ms, out 80 ms.
   Normal eligibility is [0.34,0.61] (204–366 ms at 600 ms). Skill uses
   technique [280,380) ms, fractions [0.394366,0.535211) at 710 ms.
   Source samples 13–21 and 17–22 are diagnostics only. Keep Dot's live
   montage sampling, swept blade, obstruction, glow and hit policy intact.
4. Evade preempts the upper action only when gameplay grants it. Release
   locks and use the accepted directional evade clip if available. Otherwise
   use the directional sword run as a visual fallback along the actual evade
   vector (B for neutral backstep), with the cadence cap, no extra root motion
   or fabricated immunity. Blend back to the current gait on recovery.
   No dedicated roll is generated. Airborne fallback keeps a sword carry
   above the jump legs. Real hit reactions and death override the full body
   after SwordUpper. Stop the attack via existing teardown, clear charge
   and trails, do not resume a cancelled action. Death stays latched until
   respawn. Reset clocks and input state on possession change.

## Adapter cutover for Dot

At fcd2bd1 StartSlash rejects absolute clips. UpdateGuard also expects additive
sequences. Merely changing paths will fail. Preflight the entire graph,
slot, skeleton and all 29 sequences before permitting combat in v5. Enable
only while idle, with no existing attack/charge/evade or reaction. Stop the
old guard, clear its mobility exemption and bypass UpdateGuard in sword v5.
Point both NormalAnimation and PlantedNormalAnimation at Slash, and both skill
selectors at Skill. Require non-additive in the v5 path, retain the v4 gate
elsewhere. Keep AttackMontage ownership, CanMobility, StopSlash, normal input,
charge release, target handling and shared costs. Roll back graph and selectors
together if preflight fails. Keep the old graph for unequipped operation only.

## Evidence and acceptance

An independent numerical replay on the synthetic rig sampled 560 motion/cut
combinations. Estimated contact widths were 228–234 cm normal and 231–235 cm
skill. The committed Python validator also checks loop seams, FK joint motion,
ankle residuals, guard endpoints and action composition. The commandlet repeats
moving-path checks using the local mannequin before writing. These tests model
full slot weight, unit socket scale, hand offset (−5,0,0) and local blade Z
13–90 cm. They cannot verify compression, live blend weights or collision.

In PIE compare carry, charge, diagonal reversal, locked strafe, sprint attack,
attack from rest into movement, evade and stagger at 30/60 fps in both views.
Log the actual world socket samples and pawn-relative base/tip widths during
eligibility. Compare to the bake at matched phase. Check for arm pop on
interrupt, foot skating, wrist roll, camera clipping, missing contacts and
duplicate damage. Angel's visual playtest decides acceptance.
