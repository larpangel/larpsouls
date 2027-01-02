# Clash initiative playtest

Isolated experiment on top of Steel Assist v2 (168d0b6). [Design handoff](https://github.com/larpangel/larpsouls/issues/1#issuecomment-8312031524). Keep the checkpoint and integration branch separate until native testing.

## First five minutes

1. Build the editor target and start the combat map. Leave `ls.SteelClash 1` and `ls.BladeBind 0`. In Experimental / Clash Initiative check **Momentum on direct clashes**. Apply settings. Unchecking restores v2 soft attack deflection. Guard AI and `ls.ClashChoreo` remain independent.
2. Press **K twice** from a fresh session for the contact view. F10 still controls the regular combat log. In Experimental set time scale to 0.25 for a clearer view. Keep normal slash duration fixed.
3. Swing into the enemy's swing. Cyan is you, orange is the enemy. The snapshot shows both measured blade centerlines, a sphere at contact, and wrist arrows showing requested displacement. The two bars share the longer recovery as their scale. They empty in simulation time and show a green dot at the configured deadline. They cannot predict another action lock or a separate hit reaction.
4. Try equal masses, then set your mass to 2 and the enemy to 1. Switch the two and repeat. Change back to 1 and 1. For a speed-only comparison set phase weight to zero. Raise the neutral margin for more ties.
5. Test late block, perfect RMB, glancing tolerance, wall, intentional miss, held LMB through recovery, moving versus planted attacks, both cameras, and an interrupted swing. No initiative on a forecast, guard or history-only touch. Check damage before and after impact separately. An earlier body hit or an already launched projectile can still resolve. No follow-up damage is granted by winning.

### Debug controls

| Command | Effect |
|---|---|
| ls.ClashDebug 0 | Hide new overlays. Existing snapshots expire naturally. Keep the single outcome log. |
| ls.ClashDebug 1 | Show winner, shares, speeds and recovery times. |
| ls.ClashDebug 2 | Add the world snapshot, wrist arrows and countdown strips. |
| ls.ClashDebug 3 | Also log forecast nudges, overlapping sweep intervals and soft contacts. Noisy during active swings. |
| ls.ClashDebugSeconds 2 | Set snapshot lifetime from 0.2 to 8 seconds. |
| ls.SteelClash 2 | Existing steel contact and wrist tracking diagnostics. Return to 1 afterward. |
| ls.ClashChoreo 0 | Compare unaided swings. Restore 1 afterward. |

K cycles levels 0–3. World drawing requires a debug-draw-enabled build. Search the Unreal log under Saved/Logs for **LSClashV1**. Pairs are ordered player, enemy. **LSClashPlan** is a forecast, **LSClashProbe** reports current intervals and endpoint gap, and **LSClashSkip** records a soft or excluded contact. Endpoint gap alone does not determine collision. For strict diagnostics set blade clash backtrack to zero and `ls.SteelAssistRadius 0` (restore 80 ms and 5 cm or your previous values afterward).

From repository root, replace the example log path and use a fresh CSV filename.

```sh
python Tools/clash_report.py Saved/Logs/Larpsouls.log --csv clashes.csv
```

The report counts outcomes and fallback ties and flags malformed data, impossible score totals, duplicate action pairs, and inconsistent recovery order. Use one play session per log where possible. A backwards game clock resets pair tracking. Plans, probes and skips are separate diagnostic counts, never a denominator for a win rate.

## Design and tuning

The score samples the same station 70% along each active blade. It subtracts actor translation and integrates the pre-impact path over up to 65 ms of simulation time. Character rotation, aim, the authored clip and evaluated IK can all affect speed. Both sides use the same interval. A discontinuity, actor change or new swing invalidates history. Less than 12 ms of evidence, invalid speeds or two stationary blades give a neutral fallback. A stationary blade can lose to a moving one.

For each side, momentum is effective mass times measured speed. The signed advantage is a weighted mean of the normalized momentum difference and the difference in phase drive, where drive is 4p(1−p) for normalized montage phase p. Phase weight is capped at 35% of momentum weight. The displayed shares are (1 ± advantage)/2. They are scores, not probabilities. Default weights are 1 and 0.12. A gap within 0.12 is mutual, including a 56/44 split. Mass is a per-side tuning stat for the current test sword.

| Outcome | Recovery | Requested wrist displacement at intensity 1 |
|---|---:|---:|
| Advantage | 140 ms | 3 cm |
| Mutual | 220 ms | 6 cm |
| Disadvantage | 420 ms | 11 cm |

The winner, mutual and loser settings use non-overlapping ranges to preserve order. Recoil intensity scales displacement up to the existing 12 cm arm limit. Zero removes displacement while keeping interruption. Both swings finish. The existing arm solver samples the contact phase, preserves its support-hand constraint and fades the pose back toward locomotion. Enemy AI resumes its normal distance, facing, visibility and reflex decisions after recovery. There is no forced counterattack. The settings do not change bind mode, parry rewards, damage multipliers or movement speed.

## Verification

- All ten standalone C++ suites compiled with GCC in C++17 mode and passed. The initiative suite also passed with address and undefined-behavior sanitizers. Leak detection was disabled because the host tracing environment blocked LeakSanitizer.
- 100,000 randomized fighter swaps, 12,000 constant angular tempo trials at 30–240 FPS and 0.25–1 time scale. Maximum measured chord-speed error 0.4623%. All selected tempo outcomes matched. Very close margins on changing authored motion can still flip near a threshold.
- 36 rotating tapered crossings and 36 vertical misses at four frame rates and three time scales. Also checked duplicate/cancelled pairs, late invalid samples, unequal masses, dead zone boundaries and soft-only contact.
- Both Python parser tests passed with fixtures. Reproduce the new checks with the following commands.

```sh
g++ -std=c++17 -O2 -ICombatLab/include CombatLab/tests/clash_initiative_test.cpp -o clash_test
./clash_test
python CombatLab/tests/clash_report_test.py
```

Pending native UE build, saved settings round trip, input mapping, PIE, visual review of both wrists and support grip, real timing logs, collision ordering under low FPS, and laptop frame cost. The simulations do not exercise Unreal montage callbacks or game assets.
