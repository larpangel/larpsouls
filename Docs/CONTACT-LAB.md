# Contact Lab v1

Experimental branch based on 85c3293. The accepted build is unchanged. Attack clashes, reactive enemy guards and arm IK affect standalone gameplay here. The optional observer and native cut estimates remain separate.

## Recorded pose cross-check

Run `python CombatLab/tests/steel_pose_audit.py Saved/AuthoredPoseAudit.json` from the project root with NumPy and the local audit recording. The recording and authored clips stay local. This test reconstructs hand orientation from the recorded wrist and blade endpoints with the original grip offset. It assumes a stationary actor, zero aim pitch and 600 ms normal attack. The reference interpolates between the recording's 1% phase samples. It does not evaluate the live rig.

The idle blade points 16–24 degrees below horizontal. The default idle and swing clips are unchanged. An 80 ms montage fade previously let the shoulder return to idle during a 140 ms bind. Pairing each active wrist sample with every idle shoulder sample put the most distant targets 68.73 cm (A) and 39.22 cm (B) beyond arm length. Matching the original planted clip at contact removes this geometric deficit before any recoil, actor motion, joint limits or blend. Moving characters use the existing upper-body overlay. The guard uses the same 144 ms pose as the guard graph. No additional arm reach is granted.

The two normal clips can rotate the weapon by over 160 degrees between 30 FPS samples. LSBladeArc reads intermediate hand transforms from the original clips. It preserves both measured endpoints and interpolates the difference between clip and world motion. Each shorter interval retains its rotation safety check. Other clips and inconsistent transforms use the earlier path. Per-frame query work can increase on these fast turns. Player and enemy sweeps and steel checks share the refined path. The independent debug observer still sees only frame endpoints and may skip a contact the gameplay solver sees.

| Stationary 30 FPS replay | A | B |
|---|---:|---:|
| Peak step before / after | 162.4° / 25.5° | 171.5° / 23.4° |
| 95th percentile blade-axis error before / after | 32.86° / 0.96° | 24.04° / 1.02° |

The offline test covers 101 contact phases and 21 offsets within a frame per clip per FPS. At 120 and 240 FPS these 600 ms swings keep the original sampling. The 30 FPS figures describe interpolated recorded poses, not measured in-game accuracy. Both full link and PIE remain unverified. Check offhand placement, movement, actual tip clearance and timing in both views before merging.

## Two attacking blades and arm IK

Build this branch separately with the accepted assets and a full Development Editor rebuild. Start standalone PIE with one armed opponent. No new clips, physics assets or skeleton edits are required. The default is `ls.SteelClash 1`.

1. For a clean attack test set `ls.EnemyGuardMS -1`, `ls.SteelClash 2` and `ls.ContactProbe draw 1.15`. Start at 30 FPS. Let the opponent commit first, then swing across its blade. Try an earlier and a later release. Only the overlapping active intervals count. Yellow probe markers alone include idle crossings.
2. Look for a "steel" event in LogLSArmed and a stop in LogTemp. Check that both swings break off and neither gets a later melee hit from that swing. A body sample before the clash still counts. Test a charged swing both before and after wave emission.
3. Magenta marks each right hand target and green marks the evaluated hand. Compare wristError during hold. During the white release line the gap should intentionally grow as animation takes over. Record a clip and the steel log if the offhand detaches or a wrist flips. Repeat at 120 FPS, moving sideways, aiming up/down, in both views and beside a wall.
4. Restore `ls.EnemyGuardMS 55` and try a guard versus an attack. Test dodge, charge and another slash immediately after contact. `ls.SteelClash 0` disables attack clashes independently of reactive guard. `ls.ContactProbe off` only disables the observer. Restore `ls.SteelClash 1` for normal operation.

### Timing and pose rules

The armed subsystem runs player post-actor sampling before advancing enemy swing histories. The bridge retains a fallback for worlds without that subsystem. Both blade paths use the real endpoints and 1.15 cm radius, independent of assisted body reach. A single earliest clear contact wins. Both original attack paths stop. The enemy sweep still visits samples strictly before the stop fraction. The player's earlier samples and already launched projectiles survive. No perfect-parry reward for crossing two attacking blades.

The model uses relative contact velocity, lever arms and an approximate uniform blade inertia. Balanced slow crossed blades can hold for 140 ms. Glancing blades keep some tangential slide. A hard impact withdraws each grip according to its leverage. Guard interception uses a smaller withdrawal on the defending side. Both actors use the same contact instant. The normal impact sound and camera settings still apply.

The solver reconstructs each hand_r world transform from the interpolated weapon and its actual attachment offset. It uses the contact-phase clip, captured aim pitch and existing guard pose as references. The shoulder can swing by up to 42 degrees from that reference. The elbow follows the current bend plane, targets 3 to 145 degrees of flexion and limits the change to 65 degrees. Wrist correction is capped at 32 degrees. A nearby left hand (under 28 cm) follows the captured grip relative to the solved right hand. Root, legs, spine and bone lengths stay authored. The world target withdraws with critical damping and blends back over 160 ms. Airborne frames, large time gaps, new attacks, dodge, defense, input reset and higher priority reactions can override the correction.

### Limits

This is a short kinematic response, not a persistent physics joint. The first corrected pose is evaluated after detection. Crossings can be visible for a frame. The model cannot guarantee separation beyond arm reach or when a later motion brings the blades together. The offhand grip offset still comes from the evaluated frame. A nearby free hand can be misidentified as gripping. Initial overlaps, invalid samples, unresolvable sweeps and missing arm chains do not generate new physical constraints. Only active player versus armed enemy swings and raised enemy guards participate. Walls still use line checks. There is no general crowd solver or multiplayer authority here.

### Verification

From an x64 VS developer shell at the repository root

```
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /ICombatLab/include CombatLab/tests/steel_pair_test.cpp
.\steel_pair_test.exe
```

336 pair checks passed across 15, 30, 60, 120 and 240 FPS, including symmetry, shared translation, leverage, bind, slide, rebound, parallel and invalid inputs. Combined with the other two suites, 6,240 native checks passed. All three modified Unreal source files compiled individually with UE 5.9 headers. A full module build, animation asset validation and PIE are still pending.

## Reactive enemy guard

Rebuild the branch in a separate project with the accepted assets. Start standalone PIE. Use `ls.EnemyGuardMS 55` for the default reaction delay, `ls.EnemyGuardMS 0` for faster testing or `ls.EnemyGuardMS -1` to disable. The timer allows another 55 ms for the existing upper-body pose. Tick and animation timing can add delay. No new animation is installed.

Ready armed enemies with a defense clip can reserve a guard when they see an actual player slash within 235 cm, inside their frontal 120 degrees, and aimed generally toward them. No reaction to holding charge alone. An existing attack, charge, montage, cooldown, stagger, airborne state, physical hit reaction or knockback takes priority. Each attempt lasts at most 620 ms after raising, has a further 320 ms cooldown and cannot repeat for the same swing.

The active player slash and guard use both world sword transforms sampled together. A closing steel contact after the raise delay, with clear paths to both grips and blades, interrupts through the existing 80 ms montage stop and impact feedback. Earlier accepted damage stays. An earlier projectile survives, a release at or after interception is suppressed. No automatic cone immunity, perfect parry or stamina reward. Existing assisted body sweeps can still hit first.

Try approaching before the enemy commits, swing straight into the guard, then aim around it. Look for "enemy steel intercepted slash" in LogTemp. Repeat from behind, during a committed bot slash and with guard disabled. Use `ls.ContactProbe draw 1.15` for blade evidence. The observer sees idle crossings too. Check both views at 30 and 120 FPS. If the bot raises but misses, record its blade alignment before changing the radius.

Native regression from the repository root in a VS developer shell

```
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /ICombatLab/include CombatLab/tests/enemy_reflex_test.cpp
.\enemy_reflex_test.exe
```

36 guard checks and 5,868 contact checks passed.

## Cut damage experiment

After rebuilding, use `ls.ContactProbe cuts 1.15` in standalone PIE with two equipped sword characters. Swing just past the target, barely touch with the tip, then step closer and repeat. Cyan shows the blade. The short red-to-green segment shows the measured length at first contact. The percentage and LogLSContact scale estimate the fraction of authored attack damage. Stop with `ls.ContactProbe off`.

This mode uses the upright movement capsule of the other sampled sword character, including its translation. It can read wider than the visible body. It shows raw contact estimates even outside attack windows and through defenses or walls. It changes no HP. For gameplay use the body decision from simulate after arbitration, never a probe value.

At first touch, penetration is zero. Once a real hit is confirmed, engagement measures how much blade lies within 3 cm of the capsule surface at that instant. This band never extends hit range. A smooth curve reaches full coverage at 18 cm. Multiply coverage by relative inward speed normalized from 12 to 650 cm/s, then map the product onto 10% to 100% of authored damage. Slower contact arrests without chip. Adjust cutBand, fullEdge, fullClosing and chip in Tuning. Only body cuts use this curve. This is for slashes, with no separate thrust profile or edge alignment yet.

A 60 cm test blade moving at 800 cm/s across a 12 cm radius body gave 10.9% grazing, 57.5% partial and 100% broad contact at 15, 30, 60, 120 and 240 FPS. These are examples on one trajectory. A fast tip with substantial engagement can still hit hard. Identical relative motion gives identical results even if both actors translate together.

## First in-engine check

Build the branch in an isolated project with the accepted content and a full Development Editor module rebuild so Unreal discovers LSContactProbe.cpp. Start standalone PIE with two equipped characters. Open the console and run `ls.ContactProbe draw 1.15`. The last number is the radius in cm, allowed range 0.2 to 4. Use `ls.ContactProbe log 1.15` to omit drawing. Run `ls.ContactProbe off` for totals and to detach. Disabled on startup, in Shipping and in network sessions.

1. Verify cyan lines on both world blades in TPP. Check FPP agreement separately. The viewmodel has no independent collision. Missing cyan means check sword asset, hand socket, animation class and pose updates before tuning.
2. At 30 FPS, cross blades fast, then hold them together and slide apart. Look for one yellow marker per entry, with a normal. A marker is historical and lasts 250 ms. Current poses can already be apart. Re-entry requires separation by another 0.5 cm. Starting overlapped does not earn a clash.
3. Repeat with a near miss and at 60 FPS. Compare radii 0.8, 1.15 and 1.5 on the same motion. Pick the smallest radius that still reads as touching. Check hilt against tip as well as tip against tip.
4. Try beside a doorway. Red means a current-world Visibility or Pawn trace obstructed a body-to-grip or grip-to-contact segment. This is a diagnostic, not historical wall CCD. Other actors can obstruct it.
5. Save LogLSContact lines and the off summary, plus a clip for a surprising contact. u/v are fractions from blade base to tip. Speeds are cm/s. Look for uncertain predictions, skipped transitions and missing pairs. Idle contacts count here. The observer itself never changes gameplay. Disable attack clashes and reactive guards for a baseline comparison.

The observer samples post-actor tick, using the configured mesh attached to the full-body sword character. It never scales length by assisted reach. It discards changed meshes, scale jumps, gaps over 125 ms, turns above 120 degrees and large position jumps. Inspect discontinuities before increasing radius. Straight interpolation of the grip and shortest-arc rotation cannot recover hidden reversals within one frame.

## Reproduce the native experiment

From the repository root in an x64 VS developer shell run

```
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /ICombatLab/include CombatLab/tests/contact_test.cpp
.\contact_test.exe
```

MSVC 14.44 passed 5,868 checks. The fixed seed produced 288 contacts in 4,000 moving pairs, matching all 288 dense witnesses with zero unresolved queries. The reference checks up to 2,049 instants per pair and shares closest-point math. It checks advancement, cannot prove absence of missed events and is supplemented by analytic cases. The timed loop excludes generation and reference search. One local run took 0.904 microseconds per pair over 200,000 queries. Neither this timing nor the UE translation-unit compile establishes in-game performance.

## How to use the solver

- contact_geometry.hpp interpolates world-space start endpoints around a moving pivot. Use cm, radians, seconds, unit axes and one common capture interval. A rounded segment represents steel or a body region. An oriented finite box represents a shield or wall. These approximate surfaces, without triangle meshes or edge alignment. Swept pivot spheres reject distant pairs. Conservative advancement uses relative translation and both angular speed bounds. A second bound uses endpoint and corner accelerations along a separating plane. The default query has a 0.001 cm tolerance and a 96-probe budget.
- contact_scene.hpp takes one weapon per action with stable nonzero IDs. Give passive swords states too. Use normalized active intervals, split at state transitions and supply a release inside the action interval when relevant. Call simulate on copies of action and guard state. An initial penetration, invalid query or exhausted budget rejects the batch without spending guard or awarding damage. Subdivide uncertain intervals. For penetration restore the last clear pose or separate before retrying. A rejected batch can delay unrelated pairs, so keep batches local.
- contact_response.hpp sorts contacts by absolute game time. Within 100 microseconds of the earliest event in a group, wall precedes shield, steel, body and launch. A stopped action loses later events. An earlier release survives. The first cut stops that swing. Very slow inward contact arrests without damage. A passive unbraced sword can be swept aside. Leverage depends on contact distance from the hand. Fast tangential motion glances, even pressure with both braced can bind for 140 ms, and a square impact rebounds.
- Only a physical steel or shield intercept can spend the existing one-perfect-per-press guard. A later paid block uses the existing multiplier. A direct exposed body hit bypasses guard in this experiment. Guard facing is approximated from pivots. Supply the gameplay facing and stamina ledger before live use. Keep guarding weapons passive during a guard to avoid ambiguous attack ownership.
- constrain proposes a rigid impact pose with bounded slide and withdrawal. If the arm cannot reach, disengage and recover. Re-sweep corrected paths before applying them. Mount models a damped local camera attachment driven by contact. Apply after raw aim and keep projectile aim independent. Neither helper drives bones, the pawn or the camera in this branch.

## Before enabling broader physical response

First compare captured crossings with video. Then run the full queue in shadow against the existing hit and projectile decisions. Resolve remaining time after each correction, including persistent contacts, release and re-entry. Validate wrist reach and authored recovery in both views before increasing the number of opponents. This prototype invalidates stopped paths without reconstructing the rest of the frame. It does not yet prevent visual clipping. Leave existing held-input handling intact.

The observer scans characters and pairs quadratically. For crowds, index swept bounds spatially, partition interacting groups, reuse scratch buffers and track tail cost. For multiplayer, keep the server authoritative over poses, input timestamps, stamina and release. Record both trajectories on the same clock, use persistent network IDs and replicate confirmed outcomes. Engine object IDs in the observer are local only. Floating-point replay across clients is not guaranteed.
