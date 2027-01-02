# Sword v5 runtime integration

The arena now preflights the 29 generated absolute sequences against the player rig and installs `ULSSwordAnimInstance`, a native animation proxy. The original template animation class is retained for rollback; disable `bUseSwordV5` in Larpsouls Sword Visual project settings to use the v4 path. Missing/mismatched assets also fail back to v4. No Blueprint assets are overwritten.

The native proxy evaluates the sword-specific directional gait continuously, preserving one normalized gait phase across speed and direction changes. It blends adjacent headings, walk/run/sprint, and idle. Charging draws then holds a sword pose over the spine branch. The absolute SwordActions.SwordUpper montage is evaluated over this base; pelvis and legs retain their gait. DefaultSlot remains available for full-body template reactions. No gameplay input, stamina, damage or movement speed is authored by the animation proxy. The slide/evade uses measured velocity with the existing root-motion source; a dedicated roll and airborne/jump gait are not yet authored. Animating these is a later visual pass, not a change to gameplay.

The local source-only generator and tests are described in [SWORD-LOCOMOTION-V5.md](SWORD-LOCOMOTION-V5.md). Camera and collision integration are independent from clip names. When v5 is active the actual montage clip is absolute, not additive; the old looping guard is bypassed. The same normal/skill clips drive moving and planted attacks; tune timing/active windows using the existing settings. The log retains the older 'weighted slash' diagnostic label, but the separate 'v5 sword locomotion active' message confirms the graph in use.

Local verification on UE 5.9:
- Python passed 1,359 poses and 560 moving path cases.
- Baked 29 sequences, zero errors, one API deprecation warning. Assets remain local (not on GitHub).
- Native editor build completed with one parallel action.
- Standalone combat arena at a 60 FPS cap initialized the new 29-clip graph, launched and recorded moving/planted normal cut widths 238–240 cm; FPP eye logged (-3,0,64) cm.
- Visual approval, 30 FPS and actual damage/charge/obstruction/reaction acceptance are separate gameplay checks. Do not claim the motion quality or every combat case is verified solely from geometry.
