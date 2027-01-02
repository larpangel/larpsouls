# Long arc v4 | choreography handoff

Source-only alternative for 0ae0e196. No bridge edits or asset selection changes.
The shoulder starts unwinding before the blade leaves its high outside load.
The elbow opens into a descending diagonal cut, the free arm draws back and
the wrist carries through before returning low. The skill starts at the charge
guard. The run clips keep pelvis, root and legs at the additive reference.
Plant clips shift the pelvis a few cm and solve toward the idle foot anchors.
The chest travels from −16 to +19 degrees. No root travel.

## Edit and preview

Edit POSES in [the generator](../Tools/Generate-LongArcSwordAnimations.py).
The first two columns are normalized normal and skill time. Reach is the fraction
of measured upper arm plus forearm length. Change the arm angles to steer the
wrist, blade angles for edge direction, grip roll for the fingers. Keep key
times strictly increasing and both endpoints in guard. The second row doubles
as charge guard. The sampler interpolates these controls before solving each
frame, so the blade does not stop at intermediate keys.

From the repo root, run `python Tools/Tests/Validate-LongArc.py --svg long-arc.svg`
with standard Python 3. Open the local SVG for four overhead views. Gold marks
the tip, teal the collision base, lighter blades occur later. Omit the flag
to run without writing a file. Keep previews and generated assets local.

## Estimated contact paths

Centimetres in component space, +Y forward, −X character right. Values below
come from an independent offline numerical replay of the pose table, not UE.
The proxy uses a 60 cm arm, 19 cm shoulder radius and shoulder height 143 cm.
It includes yaw and planted translation, omits spine lean displacement and
assumes unit scale, socket hand_r, offset (−5,0,0), identity grip rotation.
Base and tip are the bridge's local Z = 13 and 90 cm after that offset.
Width is max X minus min X. Bearing spans use atan2(X,Y) at the pawn origin.

| Clip | Base width | Base Y range | Base bearing | Tip width | Tip Y range | Tip bearing |
|---|---:|---:|---:|---:|---:|---:|
| SlashRun | 103.1 | 39.1–74.4 | 95.2° | 228.9 | 85.9–147.7 | 104.7° |
| SlashPlant | 105.5 | 42.0–75.4 | 95.0° | 231.3 | 85.2–149.3 | 104.6° |
| SkillRun | 103.7 | 38.3–73.9 | 96.4° | 231.0 | 84.5–147.4 | 106.5° |
| SkillPlant | 106.1 | 41.2–75.1 | 96.1° | 233.4 | 83.8–148.6 | 106.4° |

Normal run tip moves from (−130,86,166) through (1,148,138) to (99,89,111).
Active reach is 94.4–97.8% versus 69% at rest. Source frames 13–21 of 36
fall in the normal 34–61% window at 0.60 s. Skill frames 17–22 of 42 fall
in [280,380) ms at 0.71 s montage duration. Peak tip steps are 43.2 cm
normal and 63.7 cm skill across the two variants. Check the fast skill at
30 fps for skipped contacts and visible strobing. Retest after timing changes.

## Dot's Unreal check

With the editor closed, use the same local UE 5.9 Python commandlet as the
weighted generator, substituting Tools/Generate-LongArcSwordAnimations.py.
New sequences in /Game/Larpsouls/Animations use LS_Long + the four clip names
above + _v4. Guard and ChargeGuard use the same pattern, 30 frames. All use
60 fps. Existing paths are skipped. Bump the suffix when iterating.

1. Check LS_LONG joint steps and printed FK metrics from the actual idle rig.
   The bake rejects wrist misses above 1 mm and local right arm steps above 90°.
   Check for wrist flips, clipping, planted foot drift and unnatural shoulder
   twist in slow motion. A short wrist path despite good tip width is a failure.
2. Preview all six together on a local test configuration. Verify the moving
   lower body, guard transitions and first-person clearance. Compare the live
   blade trace with the contact sheet in both views at 30 and 60 fps.
3. Record actual component-space base/tip samples during damage eligibility.
   Additive locomotion, rig proportions, grip overrides, compression, montage
   blends, tick order and camera-driven pawn rotation can all change the path.
   A wide proxy arc cannot establish collision coverage or visual acceptance.
   Revert asset selections to the weighted clips if the result regresses.
