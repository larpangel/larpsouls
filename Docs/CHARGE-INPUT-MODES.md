# Selectable sword skill input

Defaults to **Hold LMB**, as requested. Open Esc > Settings > Combat Controls,
select a mode, Apply, Back/Esc, release combat keys and press again.

| Mode | Normal attack | Charged skill | Parry |
|---|---|---|---|
| Hold LMB (default) | LMB tap <140 ms; attack on release | Hold LMB, cue at 140 ms, release at ≥350 ms; 140–349 ms cancels | RMB tap preview only |
| Hold E | Immediate LMB press | Hold E ≥350 ms then release; early release cancels | RMB tap preview only |
| Legacy RMB + LMB | Immediate LMB without chord | Hold RMB then LMB ≥350 ms, release either (legacy option may require LMB release) | RMB tap preview only |

Full charge remains 1200 ms. In hold-LMB mode threshold and charge fraction
count from original press, not from the later cue. The host advances the
same monotonic input clock once per game update; edge timestamps are
frame-quantized. No repeat/autofire, retroactive normal attack, buffered
ineligible gesture or second cast. An exceptionally skipped cue tick can
still classify a late release by elapsed time, never turn it into a tap.
E is non-consuming/inert in the other modes. RMB parry is still preview,
not a damage block.

All modes emit the existing ChargeStarted/ChargeCancelled/SkillAccepted
events, so the authored/placeholder stance, audio, glow and FPP motion
share the same accepted action path. Only accepted skill release requests
the existing Timeline; no timeline, stamina, damage, dodge movement,
mouse sensitivity or camera changes. Skill costs 18 of 100 stamina as
before, and the existing 280/100/330 ms technique is unchanged.

Settings save persists the enum; the arena applies it on returning to
gameplay. Input canceled by Enhanced Input is explicitly cancellation,
not release. The bridge clears queued edges on focus loss/menu,
rebuilds boolean mappings with ignore-pressed-keys-until-release on
resume/mode switch, and waits for neutral combat keys before accepting a
fresh press. It also disarms pending input while another montage/evade/
technique makes it ineligible. Mode selection never casts a skill.

## Validation

`sh CombatLab/run-charge-tests.sh` (legacy) equivalent native compile/test:
30 checks passed. `sh CombatLab/run-charge-modes-tests.sh` equivalent native
compile/test: 75,716 checks passed, spanning every integer hold duration
0–1450 ms across eight cadences (1–2000 ms), all thresholds, mutual-gesture
suppression, mode-switch/flush/interrupt, stale releases and unchanged
timeline cost on accepted releases.

UE compile and live validation remain pending. Test short LMB (<140ms),
cue-to-minimum release (cancel), 350ms and full charge, both views/audio
on accepted release, mode Apply/Back with buttons held, focus loss during
charge, press during attack/recovery/evade, and E/nonconsuming behavior
in other modes. Compare RMB preview and directional dodge before/after.
