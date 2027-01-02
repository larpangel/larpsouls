# Tapered steel and edge quality

The experiment applies to standalone player versus armed enemy attack clashes and enemy guards on the original LS_TestSword. Build this branch separately with the accepted assets. No changes to HP rules, authored clips or the accepted baseline.

## Try it

- `ls.SteelClash 2` displays both scores on a confirmed steel response and logs player/enemy zones (1 near guard to 12 at tip), shape mode and response.
- `ls.TaperedSteel 1` is the new default. Use 0 to compare with the 1.15 cm round model. Disable reactive guard with `ls.EnemyGuardMS -1` to isolate crossing attacks. Restore with 55.
- `ls.EdgeRoll 5` sets the normal A wrist adjustment in degrees for both actors. Compare 0 and 5 on consecutive A swings. The setting is capped to ±15. B, heavy, idle and the guard reference have no added roll.
- `ls.ContactProbe cuts 1.15` displays the earlier capsule damage estimate and the new edge quality separately. This optional body observer still uses endpoint samples, a round blade and upright capsules. It ignores action eligibility. Its draw mode is also a round diagnostic. For actual steel results use the clash log.
- Restore `ls.SteelClash 1` and `ls.ContactProbe off` after recording. To compare the original geometry and wrist together set both TaperedSteel and EdgeRoll to zero.

Watch wrist turn-in and release, two-hand grip and low-frame-rate timing. Try edge-first versus flat, then a tip graze near a wall. Debug scores do not feed damage or parry. A stationary guard can block with zero cutting score.

## Model

Three diamond rings at local Z 13, 78 and 90 cm follow the source mesh dimensions within the active steel span. This is a convex approximation of the placeholder, excluding the crossguard and the last centimetre. Other profiles and unsupported scale use round fallback. A 2.6 cm enclosing radius per uniformly scaled blade avoids discarding wide edge contacts. The narrow phase uses separating axes from faces and edge pairs. It advances in time with bounds on projected motion and angular acceleration at every vertex, including roll around a fixed centerline. Contact response retains the existing leverage, bind and recoil model. Near-degenerate support ties and initial overlap remain limitations. The solver does not guarantee visual separation.

At the contacted station the tangent is grip velocity plus angular velocity crossed with the station offset. Remove the component along the shaft and measure absolute alignment with the local X edge. Incidence is the positive fraction of station speed moving inward along the contact normal. Quality = 100 × alignment × sqrt(incidence). Both edges count, and a pure twist or purely axial thrust has zero slash quality. The geometry uses actual surface velocity including roll. A high-quality cut need not point straight at the opponent.

## Fitting and replay

A deterministic offline parameter search tried seven settings from -15° to +15° in 5° steps. The wrist rotates around local Z, so the 5 cm attachment offset moves with it. The fit scores the full active portion at constant roll. The graph blends it by montage weight. No in-game learning or aim steering. A fast combines body and steel objectives equally with a penalty of 0.015 points per squared degree. Changes need a gain of 0.5 after penalty. Alternate and heavy were screened on the body grid and retained their original roll. Only A was varied for steel trials.

| A fast validation | Original | +5° |
|---|---:|---:|
| Torso | 71.22 | 76.51 |
| Steel | 48.49 | 47.60 |
| Equal-weight mean | 59.86 | 62.05 |

The torso grid uses a round blade against an upright capsule and holds out every third baseline zone, including the tip. Missing a baseline entry counts as zero. Steel validation holds out every third timing offset. Steel averages count confirmed collisions, whose membership changes with roll. These are correlated samples from the same clips and a proxy score. They do not measure player preference or runtime accuracy.

Run in a VS x64 developer command prompt with NumPy and local pose recording. Keep generated files in Saved.

```bat
python CombatLab\tests\sword_orientation_audit.py Saved\AuthoredPoseAudit.json Saved\sword_frames.txt
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /ICombatLab/include CombatLab\tests\tapered_steel_test.cpp /FoSaved\tapered.obj /FeSaved\tapered.exe
Saved\tapered.exe < Saved\sword_frames.txt > Saved\steel_fit.txt
python CombatLab\tests\fit_edge.py Saved\AuthoredPoseAudit.json Saved\steel_fit.txt
```

Seven runs of 7,371 overlapping attack windows. At +5° there were 429 closing responses, seven initial overlaps and 425 dense witnesses. Zero witnessed misses, unresolved queries or lost responses on interval splitting across all settings. The time scan shares static SAT math. Additional checks include 144 independent parallel roll combinations, pure twist, monotonic alignment, and opposing tapered tips at 15/30/60/120/240 FPS. The recorded replay uses up to 1/240 s interpolation steps. Four UE translation units compiled individually including the dependent bridge. Full link, PIE and in-engine frame cost are unverified.
