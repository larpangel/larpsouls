# Armed enemies · standalone arena playtest

Base 6a5ec97684e4e4fa4e176ab2f973ec136df54df5. The optional Combat Lab module
now links AIModule privately. No input bindings, player graph edits, asset
imports or new animation sequences. The subsystem defaults on in standalone
Game/PIE with a local BP_CombatCharacter_C. Disable before startup to compare
stock behavior. Trial values in DefaultGame.ini:

```ini
[/Script/LarpsoulsCombatLab.LSArmedEnemies]
bEnabled=True
PursuitCm=1600
CommitCm=148
ContactLimitCm=215
CrowdCm=94
FacingCos=0.85
SwingSeconds=1.12
CooldownSeconds=0.26
StaggerSeconds=0.85
Damage=1.0
```

## Local requirements

Use the existing licensed retargets from [the authored setup](AUTHORED-SWORD-V6.md).
Required under /Game/Larpsouls/Animations/AuthoredLocal/ with default selectors:

- GS_Idle, GS_Attack_A_Fast, GS_Attack_A_Med (the graph also loads the charge
  and skill entries, even though these enemies only request normal attacks).
- GS_Jog_Fwd, GS_Jog_Right, GS_Jog_Bwd, GS_Jog_Left.
- GS_TravelMode_Fwd, GS_TravelMode_Right, GS_TravelMode_Bwd, GS_TravelMode_Left.
- Optional GS_Attack_B_Fast alternates after A. Without B, repeat A.

Sword asset /Game/Larpsouls/Weapons/LS_TestSword/StaticMeshes/LS_TestSword.
Use existing Sword Visual settings, authored preference enabled, hand_r,
offset (−5,0,0), no rotation, scale 1, blade Z 13–90 cm and radius 5 cm.
No passive sword collision. The graph must load the authored set on the same
skeleton. Missing required clips, sword, socket or incompatible skeleton leave
stock behavior in place. No procedural replacement or punch-with-sword mode.

## Runtime

An idle grounded BP_CombatEnemy_C with positive CurrentHP and an AI controller
with a brain keeps its existing pawn, capsule, movement, health and Blueprint
damage interface. The subsystem waits out stock attack flags and montages.
It stops brain logic and old movement, disables brain/controller/pawn primary
ticks, then directs navigation and facing itself. Component ticks refresh
movement and skeletal pose. Do not also run a separate Blueprint attack timer.
The source repo does not include the template Blueprint graphs. Verify that
no independent timer, collision callback or latent stock attack survives on
the local version. If it does, disable takeover and isolate that callback
before accepting the integration. Never clear unrelated death/despawn timers.

Bots path toward the player, face before committing, stop tracking during
the slash and separate at very close range during cooldown. Existing A/B
montages use their measured normalized windows [0.21,0.36) and [0.19,0.32).
With the trial rate this gives about 235/213 ms before the active portion.
There is no additional random idle. Recovery lasts through the clip and
cooldown. Perfect defense interrupts the montage and locks the attacker
briefly in its existing stance. There is no invented stagger animation.

Post-actor sampling clips consecutive montage positions to that window.
The moving blade is subdivided using the shared rigid motion bound. A pawn
sphere sweep from base to tip must find this player. Body-to-grip, grip-to-hit
and body-to-player sight lines check Visibility and Pawn. A discontinuity,
wall, out-of-range contact, stale swing or whiff cannot spend defense stamina.
The victim is fixed at commitment. Each attack consumes one contact before
ResolveIncomingSword. Zero skips damage and staggers, a fraction scales the
existing ApplyDamage input, one passes full damage. No generic damage fallback.
The current defender collision shape is queried at each subdivision. This is
not historical defender rewind. Test fast crossing and low frame rates.

## Validation for the combined build

From repo root, x64 VS developer prompt:

```bat
cl /std:c++17 /W4 /WX /O2 /EHsc /ICombatLab\include CombatLab\tests\armed_enemy_test.cpp /Fo"%TEMP%\armed_enemy_test.obj" /Fe"%TEMP%\armed_enemy_test.exe"
"%TEMP%\armed_enemy_test.exe"
```

1. Combine with the latest player defense on a test branch. Build the existing
   editor project with the plugin enabled. Run Lvl_Combat in standalone PIE.
   Check LogLSArmed for one takeover per enemy and correct grip and locomotion.
   A retained-stock warning can be transient during spawn. Investigate if it persists.
2. Approach, retreat, circle, break sight behind a wall and leave range. Check
   pursuit resumes, facing commits and only actual contacts hurt. No stock
   punch, invisible attacks, stuck navigation or duplicate damage. Verify a
   clean miss produces no contact log and no HP loss.
3. Check the same strike serial at 30/60/120 fps. Compare HP before and after
   against factor 1, held block .35, perfect 0. Confirm one sound/flash and
   a stopped slash on perfect, rear attacks and low stamina per player rules.
4. Interrupt by hitting an attacker during windup. Check death, ragdoll or
   despawn, lock loss, enemy health bar and fresh player possession. Check
   two attackers with distinct IDs. Test absent B, absent required asset,
   PIE exit and bEnabled=False. Keep all local assets out of Git.
