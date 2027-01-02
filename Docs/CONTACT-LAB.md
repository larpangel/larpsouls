# Contact Lab v1

Experimental branch based on 85c3293. The accepted build is unchanged. Reactive enemy guard now affects standalone gameplay on this branch. The optional observer and native cut estimates remain separate.

## Reactive enemy guard

Rebuild the branch in a separate project with the accepted assets. Start standalone PIE. Use `ls.EnemyGuardMS 55` for the default reaction delay, `ls.EnemyGuardMS 0` for faster testing or `ls.EnemyGuardMS -1` to disable. The timer allows another 55 ms for the existing upper-body pose. Tick and animation timing can add delay. No new animation is installed.

Ready armed enemies with a defense clip can reserve a guard when they see an actual player slash within 235 cm, inside their frontal 120 degrees, and aimed generally toward them. No reaction to holding charge alone. An existing attack, charge, montage, cooldown, stagger, airborne state, physical hit reaction or knockback takes priority. Each attempt lasts at most 620 ms after raising, has a further 320 ms cooldown and cannot repeat for the same swing.

The active player slash and guard use both world sword transforms sampled together. A closing steel contact after the raise delay, with clear paths to both grips and blades, interrupts through the existing 80 ms montage stop and impact feedback. Earlier accepted damage stays. An earlier projectile survives, a release at or after interception is suppressed. No automatic cone immunity, perfect parry or stamina reward. Existing assisted body sweeps can still hit first. No general attack-vs-attack interruption, persistent blade constraint, or IK yet.

Try approaching before the enemy commits, swing straight into the guard, then aim around it. Look for "enemy steel intercepted slash" in LogTemp. Repeat from behind, during a committed bot slash and with guard disabled. Use `ls.ContactProbe draw 1.15` for blade evidence. The observer sees idle crossings too. Check both views at 30 and 120 FPS. If the bot raises but misses, record its blade alignment before changing the radius.

Native regression from the repository root in a VS developer shell

```
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /ICombatLab/include CombatLab/tests/enemy_reflex_test.cpp
.\enemy_reflex_test.exe
```

36 guard checks and 5,868 contact checks passed. The two changed Unreal translation units compiled against UE 5.9. Module linking and PIE are pending.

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
5. Save LogLSContact lines and the off summary, plus a clip for a surprising contact. u/v are fractions from blade base to tip. Speeds are cm/s. Look for uncertain predictions, skipped transitions and missing pairs. Idle contacts count here. The observer itself never changes gameplay. Disable reactive guards for a baseline comparison.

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

First compare captured crossings with video. Then run the full queue in shadow against the existing hit and projectile decisions. Resolve remaining time after each correction, including persistent contacts, release and re-entry. Validate wrist reach and authored recovery in both views before enabling one opponent. This prototype invalidates stopped paths without reconstructing the rest of the frame. It does not yet prevent visual clipping. Leave existing held-input handling intact.

The observer scans characters and pairs quadratically. For crowds, index swept bounds spatially, partition interacting groups, reuse scratch buffers and track tail cost. For multiplayer, keep the server authoritative over poses, input timestamps, stamina and release. Record both trajectories on the same clock, use persistent network IDs and replicate confirmed outcomes. Engine object IDs in the observer are local only. Floating-point replay across clients is not guaranteed.
