# Sword rotation and collision audit

These checks use recorded hand poses and the Contact Lab solver. They do not change rotations, assisted reach, AI or damage. No new assets are needed. A live first-person camera, aim pitch, player steering and IK after impact are outside this replay.

## Reproduce locally

From a VS x64 developer shell at the project root, with NumPy available and the local AuthoredPoseAudit.json recording in Saved, run

```bat
python CombatLab\tests\sword_orientation_audit.py Saved\AuthoredPoseAudit.json Saved\sword_frames.txt
cl /nologo /std:c++17 /O2 /W4 /WX /EHsc /ICombatLab/include CombatLab\tests\sword_replay_test.cpp /FoSaved\replay.obj /FeSaved\replay.exe
Saved\replay.exe < Saved\sword_frames.txt
```

Keep recordings and generated frame files local. The scripts expect the original grip and 101 recorded poses per clip.

## Direction and edge

Both characters use hand_r, offset (-5,0,0) cm, zero relative rotation. The test reconstructs the hand frame from wrist, base and tip. It checks the recorded grip offset and 77 cm blade span. The placeholder mesh has a wide X axis, thin Y axis and tip along +Z. Grip and guard are excluded from the active steel span of Z=13 to 90 cm. The divisions are virtual. Splitting the mesh or attaching twelve independent damage volumes would risk duplicate hits.

Use the point score for a ready stance or thrust. It is the positive cosine between the blade axis and the vector from the grip to the target center. Idle scored 0.842 for a target directly ahead at 150 cm. For slashes use the absolute alignment between the cutting edge direction and the local travel direction perpendicular to the blade. Both edges count. Approach measures how directly that station moves toward the closest point on the target axis. These are alignment scores, not probabilities of damage.

| Attack | Player / enemy seconds | Entries of 169 | Point | Edge | Approach | Edge after +15° roll |
|---|---:|---:|---:|---:|---:|---:|
| A fast | 0.60 / 1.12 | 153 | .629 | .783 | .884 | .912 |
| B fast | 0.60 / 1.12 | 63 | .461 | .958 | .648 | .946 |
| A medium | 0.98 / 1.65 | 153 | .640 | .988 | .902 | .954 |

Each row samples the first entry against upright 20 cm radius torso proxies centered at heights of 110 cm, 70–190 cm forward and up to 60 cm to either side. A medium uses the 280–380 ms window on the 980 ms clip and the equivalent normalized heavy window on the enemy. Twelve equal sections have five stations apiece, sharing endpoints. Measurements use 241 samples per active window and a 1.15 cm round blade proxy. The two roles have the same orientation scores when rotated 180° together with their target. The station speeds change in proportion to playback rate. This checks an assumption of shared animation, not two live characters.

Across the three grids, 76 entries scored above .90 on edge alignment and below .50 on point direction. A permanent grip adjustment would trade a better A fast cut for worse B fast and medium cuts. The roll experiment rotates the edge around the blade centerline without moving the recorded path. Do not steer the point toward the opponent during a committed slash on the strength of this test.

## Crossing swords

The native replay uses all nine clip pairs, seven distances, nine lateral positions and thirteen offsets in attack timing. It approximates recorded paths at intervals up to 1/240 s, checks both actor orders and scans 33 instants per interval with the same closest-segment function. It stops at first response or initial penetration. This directly tests clash(), not Unreal tick ordering or a separate exact mesh solver.

- 7,371 overlapping attack windows, 121,798 intervals and 454 closing responses. All 454 dense witnesses detected. Zero unresolved queries and zero lost responses after splitting the contact interval.
- Seven overlaps were classified separately. No new impact was awarded for starting inside another blade.
- 125 of 144 section pairs occurred in recorded replays. Independent controlled perpendicular crossings passed all 144 station pairs, including the expected times and locations.

## Roll-sensitive shape check

The current round model always touches at 2.30 cm center separation for parallel blades. The placeholder has tapered diamond sections. In 1,728 controlled cases (12 stations and two independent 12-angle rolls), a 2D separating-axis comparison gave a mean absolute difference of 0.699 cm. The proxy touched up to 1.905 cm early or 2.689 cm late. These are distances in constructed cases, not measured gameplay error rates.

| Section | Edge to edge | Edge to flat | Flat to flat |
|---|---:|---:|---:|
| 1 near guard | 4.989 cm | 3.277 cm | 1.565 cm |
| 6 near center | 4.164 cm | 2.796 cm | 1.427 cm |
| 12 near tip | 1.101 cm | 0.761 cm | 0.421 cm |

In an additional 1,440 aligned spacing checks, 135 registered only with the round proxy and 193 only with the diamond. The reference applies to aligned parallel slices, not arbitrary skewed or moving triangles. A future roll-aware query should use a conservative envelope that covers the widest section before testing the thinner profile. Filtering only the current capsule hits cannot recover missed edge contacts.
