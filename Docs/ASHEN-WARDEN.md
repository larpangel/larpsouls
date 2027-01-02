# Ashen Warden arena encounter

The first successfully claimed enemy in a fresh standalone arena becomes the
Ashen Warden, tagged `LSMiniBoss`, using the existing enemy pawn, health and
damage event. The native max/current health fields are promoted fourfold
(minimum 12 max HP, preserving health fraction). No health increase on a
reclaim. Other enemies remain ordinary; no new assets or level changes.

Pattern: normal A slash → delayed A_Med heavy → quicker A/B two-hit chain →
0.65-second glowing ready pose and A_Med charged skill → repeat. Each cut
uses its own existing authored blade window, one contact/serial and the
existing world-space sweep. A perfect parry or interrupted first cut cancels
the second combo strike. A charged attack can miss normally; it is not a
guaranteed hit or ranged attack. The glow uses the existing sword material
and cancels when the montage ends, is interrupted, or the enemy is released.

Perfect parry stun is read from ParryStunMS (200–2000 ms) on each perfect
contact; no changes to normal enemy attack/cooldown timing. The existing
damage dispatch suppresses the hit and stops the montage on perfect defense.

Set bMiniBossEnabled=False in [/Script/LarpsoulsCombatLab.LSArmedEnemies]
before starting the arena to keep ordinary enemies only. Validate 20 HP
(default 5 x 4), boss HUD depletion using actual health, two chain cuts,
parry on first cut canceling followup, no extra hit on a whiff, charge glow
and recovery, and changing stun duration. Portable test: arena_boss_test.cpp.
The local authored clips and existing material are required; no asset data
has been published.
