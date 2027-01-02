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

Fresh Hold LMB presses still count from the original press. A press during
attack recovery or evade, or a hold interrupted by temporary action loss,
waits while physically down. On the first eligible update it starts a fresh
charge at zero without a second tap threshold. A release before that update
does nothing. Blocked time cannot earn charge. Releasing after charging
still requires the configured minimum. Holding never auto-fires.

In this mode LMB takes over from RMB guard, including overlapping presses.
Releasing RMB cannot fire or cancel the charge. Real edges run before the
physical LMB check so release on the first ready frame wins. A missing press
is recovered from the held state. A missing release cancels without casting.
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

Run CombatLab/run-charge-modes-tests.sh or compile CombatLab/tests/charge_modes_test.cpp
with C++17 and CombatLab/include on the include path. In PIE hold LMB through
normal and charged recovery, evade, and an RMB guard with overlapping releases.
Verify one charge cue, no progress during recovery and one stamina debit on
accepted release. Check early release, focus loss, menu rearm, short taps,
Dedicated E and legacy chord in both camera views.
