# Directional sword defense v1

RMB press raises the authored B sword pose. RMB held preserves guard; release,
attack, charge, evade, focus/menu or death clears it. 60Ã¢â‚¬â€œ400 ms adjustable perfect window (default 220 ms),
450 ms rearm, 140-degree forward cone. Each press costs 3 stamina. Perfect
consumes the press's one perfect outcome (0 damage; caller staggers enemy);
subsequent valid held blocks cost 8 stamina and leave 35% damage. Insufficient
stamina breaks guard. Rear attacks and inactive guard take full damage.
Gameplay validation must happen at the attacking actor, not by the HUD.

Settings Ã¢â€ â€™ Experimental / Parry includes a slider and numeric input in ms.
Each guard snapshots its selected duration. Enemy stagger is adjustable from 200–2000ms (850ms default); feedback intensity 0–1.5. A single cyan/pearl flash, soft edge vignette, blade glow and original layered metallic cue are perfect-contact-only. F10 toggles the bounded 12-entry
combat history below the player HUD; the latest defense outcome stays visible.
Tilde retains the UE console. Logging/display does not change damage.

Enemy integration: after real validated contact, before dispatching damage,
call the world subsystem ULSArenaBridge::ResolveIncomingSword(attacker,
defender, contact). Apply multiplier to original damage (0: skip damage and
stagger; 0.35: block; 1: normal). Never call twice per attack/defender.
The bridge does not replace arbitrary stock Blueprint damage events; the
armed-enemy replacement must stop its stock attacks while it owns a bot.

Perfect-only original cyan burst and one-shot metallic notification
LS_PerfectParry_01 (rebuild with existing Generate/Import-SwordSFX tools).
Uses existing combat audio and impact shake settings. Holding a guard never
triggers success effects. Authored GS_Attack_B_Fast guard sample at .144s
reuses existing license-local source clips; no raw asset publication.

Acceptance: guard visible in FPP/TPP; contact before 220ms blocks all damage,
late contact reduces damage; missed/rear/empty-stamina cases do not; no flash
on a whiff, no repeats across one enemy swing; perfect stagger and audio.
