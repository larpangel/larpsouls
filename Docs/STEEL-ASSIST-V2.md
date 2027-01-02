# Steel assist experiment 2

Checkpoint [Experiment Success 1](https://github.com/larpangel/larpsouls/tree/baseline/experiment-success-1) at fd0bef8. Compare fresh attacks with `ls.SteelAI 0` and `ls.SteelAI 1` (default). Change between exchanges because plans latch. Use `ls.ClashChoreo 0` to remove both versions of the paired nudge.

## Runtime

Both sides still use the authored clips, existing arm solver and measured contact pipeline. For each reachable guard candidate the planner scores five points between adjacent forecast poses. The fitted costs favor earlier interception and penalize weak tip contacts while preserving reach, crossing and silhouette terms. A utility search runs on acquisition. There is no online training or external inference.

The paired attack planner checks 13 shared clock samples. It leaves a sampled centerline gap of 1.3 cm or less alone, rejects candidate gaps of 14 cm or more, then refines the closest eligible approach with a local linear estimate. Each hand gets at most 7 cm through the existing fading IK envelope. A forecast grants no hit. The 1.3 cm test is a heuristic, so an unaided tapered collision can still get nudged.

With binds disabled, a closing, unassisted blade crossing can stop the swing and drive an 11 cm attacker wrist recoil with an 85 ms hold. The solver may reach less. The normal speed must reach 65 cm/s and at least 35% of sliding speed. The crossing angle must be 30–150 degrees, with contact at 4–85% of the guard and 4–96% of the incoming blade. These thresholds are design choices. A clean ordinary block pays stamina and gives no perfect stun. Glances retain reduced damage on a later body hit. The timed press and bind branches retain priority.

A player margin block can upgrade to a rebound only on a subsequent actual contact in the same swing and uninterrupted paid hold. The two contacts are checked in order against body samples. History and virtual volumes cannot trigger the rebound directly. An enemy reflex guard can rebound on an exact first intercept. Its existing soft margin contact ends the reflex, so it has no second-chance upgrade.

## Portable checks

From repository root with assertions enabled, run

```sh
g++ -std=c++17 -O2 -ICombatLab/include CombatLab/tests/steel_assist_test.cpp -o /tmp/steel-assist
/tmp/steel-assist
```

Grid search used 900 synthetic guards per coefficient pair (seed 1123, reward 3 per exact intercept plus 1 per clean crossing) and 1,800 attack pairs per stability setting (seed 2941, reward 1 per exact clash). The selected early, station and stability coefficients were 12, 5 and 0. The stability term did not earn its way in. A development sample informed the interpolation and gap threshold. Final evaluation used separate seeds 414191 and 414192 with 2,000 cases each at 30, 60 and 120 FPS per scenario.

| Measured on 6,000 paired cases per scenario | Experiment 1 scoring | Experiment 2 scoring |
|---|---:|---:|
| Exact guard contact before body deadline or end | 2,437 | 5,180 |
| Guard contact including 8 cm margin | 3,959 | 5,733 |
| Exact contacts satisfying rebound geometry | 1,899 | 4,008 |
| Exact mutual contacts | 3,481 | 3,514 |
| Paired nudges | 3,487 | 3,296 |

Without nudges there were 1,053 mutual contacts. The small difference between planners in total clashes may be noise. The baseline clean count measures opportunities under the new rule, not rebounds in the old game.

The harness uses synthetic rotating 77 cm blades, simplified reachable static guard poses, perturbed forecasts, a torso capsule and the portable tapered sweep. Both guard policies continue observing exact contact after a margin touch for comparison. Some attacks would miss the body. These counts measure geometry, not damage prevented or a gameplay block rate. The harness does not evaluate Unreal poses, stamina, input, walls, damage dispatch or frame cost.

## Unreal acceptance checks still required

- Build the editor target and play the combat map in both views at 30, 60 and 120 FPS. Compare A and B from each side with the same distance and pitch. Inspect the guard hand, support grip, tip path, shoulder and recovery.
- Hold RMB past perfect timing. Check a clean crossing, tip graze and a body-first hit. Trace guard_rebound and confirm no subsequent damage on that serial, no perfect stun and exactly one stamina payment. Check a tolerance touch followed by real contact within one frame and across frames.
- Release, turn away, dodge, break stamina or swap enemies after a margin touch. No carryover rebound. Repeat with a fresh perfect press and with binds enabled.
- Attack into an enemy guard. Check exact contact stops the slash and leaves movement and held charge responsive. Check overlapping active swings, mistimed swings, wide misses and a wall between fighters. Only measured steel should interrupt combat.
