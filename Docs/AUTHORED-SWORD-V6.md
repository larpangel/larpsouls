# Authored sword animation pass (v6)

Angel rejected the procedural sword choreography in v5. This experimental
profile consumes licensed authored animation, not generated joint poses.
Keep v5 as the automatic fallback; do not promote to main until playtested.

## Third-party assets (not committed)

- Epic Games, **Paragon: Greystone**: https://www.fab.com/listings/122fd7bf-6f12-4304-a930-cccbbacdaebc â€” Fab Standard License, https://www.fab.com/eula. Free at acquisition, Allows usage with AI: Yes, Generated with AI: No. Only authored animation is used in the project; no Paragon branding, character identity or art is intended for release. Do not redistribute standalone source assets.
- DOGUN, **FREE Sword & Shield Animation Pack â€” 20 Sample Animations (UE5)**: https://www.fab.com/listings/6e1bc550-9e9d-45e7-a36a-a3bfd50dac85 â€” CC BY 4.0, https://creativecommons.org/licenses/by/4.0/. DOGUN supplied the original animation; Larpsouls retargeted copies to Quinn using Unreal's IK Retargeter. Free at acquisition, Allows usage with AI: Yes, Generated with AI: No. DOGUN clips are retained for evaluation and not currently the active primary gait profile. Credit DOGUN if used in the shipped game.

Both were claimed at zero price and added to the existing UE 5.9 project.
Never add the licensed source or retargeted binaries to the public repository.
Use project-local .git/info/exclude entries:
```
/Content/ParagonGreystone/
/Content/SwordAndShield_AnimSample_Free/
/Content/Larpsouls/Animations/AuthoredLocal/
```

## Repeatable local import

Run the scripts sequentially using UE5.9 UnrealEditor-Cmd with
`-run=pythonscript -script=... -nullrhi -unattended -NoShaderCompile`.
Close the interactive editor first. Install the two listed packs locally via
Fab/Epic; do not download arbitrary replicas. Run Tools/Audit-AuthoredAnimations.py,
then Tools/Retarget-AuthoredAnimations.py once on an empty AuthoredLocal folder,
then Tools/Audit-AuthoredPoses.py. Reports are in Saved and should stay local.
The built-in UE auto-retargeter reported source UE4 Mannequin for Greystone and
target Fortnite Humanoid (the stock Quinn mesh); all 25 copies saved,
matching the existing Quinn skeleton, nonadditive and no root motion.
The asset registry listed 174 sequences across both packs.

## Native graph

The authored profile uses 4 real directional jog clips and 4 real
TravelMode (sprint) clips, with cardinal interpolation for diagonals.
The same jog clips slow down for low-speed movement; this is not
a dedicated four-direction walking gait. User-tunable clip names in
Project Settings > Plugins > Larpsouls Sword Visual. The idle loops
its actual 29.97 s sequence; a measured authored attack windup pose
is held during skill charge. A stationary attack uses the actual full-body
montage; moving attacks retain authored locomotion below the spine.
Playback cadence uses approximate planted-foot displacement per clip cycle,
measured in the retargeted Quinn pose (cm, F/R/B/L):
Jog 376/550/388/409; TravelMode 773/774/754/771.
These are estimates, not a visual foot-skating acceptance test.

Default normal clip GS_Attack_A_Fast (.60s), normal hit window .21â€“.36;
skill GS_Attack_A_Med (.80s source played over .98s); skill still has the
existing 280â€“380ms authoritative technique window (normalized ~.286â€“.388).
The default windows were chosen from actual sampled world-space hand and
blade tip paths on the retargeted clip; this is pose audit evidence, not
live collision validation. Sword local geometry and collision radius
are unchanged. Diagnostic mode 2 renders actual collision volumes.
No new hit authority, fake slash geometry or procedural joint animation.
Skills, existing controls, charge glow, camera and damage remain as before.

## Acceptance still required

Confirm the authored profile log is active, not the v5 fallback. Visually
check grip alignment, body weight transfer, sword orientation, strafe and
reverse locomotion, sprint, foot sliding, charge release, slash reach and
actual hit feedback on stationary AND moving targets at 30 and 60 FPS.
Do not mark final or merge main before Angel accepts it.

## Charge-ready presentation follow-up

Hold the initial ready pose of the same authored GS_Attack_A_Med clip at
.024 seconds rather than .16s. The measured retargeted sword tip at .024s is
approximately (-40,35,150) cm in mannequin component coordinates (+Y forward),
compared with its rearward position later in the windup. Thus the glowing
blade remains raised in front during charge. On release the accepted montage
still plays the full authored backswing and forward cut; the skill input,
stamina, active window and hit geometry are unchanged. Verify FPP framing in
game, since the official template pose copy also adjusts the arms.

## Alternating slashes, jump and aimed contact

Normal accepted taps alternate A_Fast (right-to-left) and B_Fast (left-to-right)
when started within 1.5 seconds of one another; idle gap, skill, focus loss
reset to A. A keeps normalized active window .21-.36; B uses .19-.32 from
the measured retargeted blade path. Both remain .60s; no damage or radius
change, no extra attack from hold/release, no new input buffer. The alternate
clip is optional and absent packs fall back to A.

Space makes one standard CharacterMovement jump from the ground when ready;
Shift remains evade and no crouch is added. The four optional authored
Jump_Start, Jump_Apex, Jump_Fall, Jump_Land clips follow movement state,
retaining existing melee and gait overlays. After the original 25-clip import,
run Tools/Retarget-AuthoredJump.py in the same unloaded editor commandlet
workflow to append these four assets without replacing existing clips.
They are local, not redistributed.

Camera pitch now rotates the **actual** authored spine branch during a sword
attack (down cap 55 degrees, up cap 35; editable); both observer and native
first-person pose copies inherit the pose. The hand socket still drives the
visible sword, trail and damage-volume sampler. Existing wall checks and
one-hit-per-target remain unchanged. Look downward, rather than crouching,
for low targets. This is not full-body IK or physical sword blocking.

Native UE 5.9 compile passed; all four jump clips retargeted and loaded.
Live logs confirm alternating A/B clips with their per-clip windows, reset
to A after delay, pitched attacks and Space jump requested. Visual feel
and short-target hit acceptance require playtest.
