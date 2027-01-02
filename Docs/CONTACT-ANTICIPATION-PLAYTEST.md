# Contact anticipation playtest
Separate experimental branch based on the 65% speed overlay (d0114cd underlying model). Normal player swing duration is now 1.00 s (0.60 s / 0.60). Enemy duration uses the same reciprocal speed; charged player skill duration is unchanged.

- Experimental / Playtest Speed: global standalone time scale 0.25–1.00, default 1.00. Apply and close the menu. This is global game time, independent of slash animation speed.
- `ls.SlashSpeed 0.60` default; `1` restores original playback. `ls.ClashLeadMs 140` allows confirmed steel contact up to 140 ms before the damage window for both committed attackers. Zero restores strict contact timing. Unchanged body and projectile timing; actual collision is still required. Reactive guards retain the strict player active window.
- `ls.SteelClash 3` enables bounded diagnostic forecasts of the next ~100 ms of the authored A/B normal motions, anchored to measured grips and approximate linear actor movement. Forecast uses a round proxy and cannot authorize damage or clash. `forecast (not confirmed)` entries are hypotheses, not confirmed outcomes. Actual tapered/round checks resume each frame.
- `ls.ContactProbe draw 1.15` is independent observer. Verify actual gameplay steel logs, and look for `[windup]` after an intercepted player slash. Loop with the same enemy at normal time and reduced time scale. Assess no contact without actual geometry, no early HP damage, no accidental projectile, frame cost, and stance continuity.
- Existing initial overlap issue and cross-actor event ordering concern remain open; do not treat increased eligibility as a complete fix.

Portable timing exercise: compile `CombatLab/tests/clash_timing_test.cpp` with C++17 and `-ICombatLab/include` (or MSVC /I). Verify both windup-only and unchanged body windows.
