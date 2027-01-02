# Experimental impact feedback

The native settings screen has an EXPERIMENTAL / COMBAT FEEDBACK section.
Apply saves the preferences in the existing user settings; the next accepted
slash snapshots them. The controls are:

- Impact shake strength: 0–2, default 0.65. Zero disables shaking entirely.
- Impact shake duration: 60–250 ms, default 130 ms.
- Shake on solid scenery: on by default. Includes a blocking dynamic prop
  encountered by the actual active blade sweep and a bounded WorldStatic
  contact probe (at most 24 samples per accepted swing).

The pulse triggers at most once per montage, on an accepted damage dispatch
or confirmed solid contact. It is not triggered by a miss, by duplicate
samples, by a rejected character alone, or by the unrelated line-of-sight
obstruction veto. Scenery probes are **feedback only**, never added to the
damage candidate list. Existing per-target hit dedup, active windows, HP,
impulses, obstruction checks and skill authority stay unchanged.

The camera modifier applies damped camera-local lateral/vertical displacement
and a little visual roll after the normal camera solve; it never calls
SetControlRotation, changes mouse sensitivity, yaw, pitch, FOV or aim input.
A small charged-skill multiplier (1.2) is bounded by the configured maximum.
The shake does not stack across targets, ends naturally, and resets on input
flush. Changes take effect on the next swing, not retroactively.

Portable math test: CombatLab/run-impact-feedback-tests.sh; verifies 30,030
samples including all supported durations/strength ranges, zero outside the
pulse, nonfinite input, amplitude bounds, and the skill multiplier.

Runtime acceptance: strike the dummy or box with mode 1 diagnostics; expect
one `LSArena: impact shake damageable` log per successful swing, regardless
of the number of sampled contacts. Miss in open air; expect no shake. With
scenery enabled, hit a solid wall/prop; expect scenery/solid prop logs only
for actual sampled contacts. Apply strength 0 and verify no impact logs or
motion on subsequent hits. Reopen settings to confirm persistence. Test FPP
and TPP; compare mouse counts and control yaw/pitch before and after, and
ensure movement/camera toggle/focus loss do not leave a residual offset.
