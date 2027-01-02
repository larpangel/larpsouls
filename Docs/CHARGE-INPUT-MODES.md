# Selectable sword skill input

Defaults to **Hold LMB**, as requested. Open Esc > Settings > Combat Controls,
select a mode, Apply, Back/Esc, release combat keys and press again.

| Mode | Normal attack | Charged skill | Parry |
|---|---|---|---|
| Hold LMB (default) | LMB tap <140 ms; attack on release | Hold LMB, cue at 140 ms, release at minimum timing or later; earlier hold release cancels | RMB press to parry, hold to block |
| Hold E | Immediate LMB press | Hold E until minimum timing, then release | RMB press to parry, hold to block |
| Legacy RMB + LMB | Immediate LMB without chord | Hold RMB then LMB until minimum timing; release either (legacy option may require LMB release) | RMB press without chord to parry/block |

Experimental / Sword Skill defaults to 250 ms minimum and 750 ms full
(formerly 350 and 1200). Minimum 160-600 ms, full 300-1600 ms, at least
40 ms above minimum. Tap discrimination stays 140 ms; timing changes apply
only with a neutral router at ready phase, without resetting stamina.

In hold-LMB mode threshold and charge fraction count from original press,
not the later cue. The host advances the same monotonic input clock once per
game update; timestamps are frame-quantized. No repeat/autofire, retroactive
normal attack, buffered ineligible gesture or second cast. A skipped cue
tick can classify a late release by elapsed time, never convert it into a tap.
E is inert in the other modes. RMB defense uses a separate directional
contact resolver (see PARRY-V1.md).

All modes emit existing ChargeStarted/ChargeCancelled/SkillAccepted
events so authored stance, audio, glow and FPP motion share the same action
path. Only accepted skill release requests the Timeline. Skill costs 18 of
100 stamina; the existing 280/100/330 ms technique is unchanged.

Settings save persists the mode and timings. Input canceled by Enhanced
Input is cancellation, not release. The bridge clears queued edges on focus
loss/menu, rebuilds mappings on resume/mode switch and waits for neutral
combat keys before accepting a fresh press. Settings cannot cast a skill or
change the meaning of a held input.

## Validation

Portable charge modes test: 75,770 checks passed, spanning every integer
hold duration 0-1450 ms across eight cadences (1-2000 ms), all configurable
boundaries, mutual-gesture suppression, mode-switch/flush/interrupt, stale
releases and unchanged timeline cost on accepted releases. Native acceptance:
test short LMB (<140 ms), early release, minimum/full and both views/audio;
Apply/Back with buttons held, focus loss, attack/recovery/evade and E mode.
