# Camera Lab: first-person framing v5

The camera stays attached to the pawn root rather than the animated head. Default
eye anchor remains (15, 0, 64) cm in pawn-root space; the new independently editable
`FirstPersonPullbackCm = 18` shifts it rearward along root X to (-3, 0, 64) cm. This also
applies to an existing custom/configured `FirstPersonOffset`. It leaves FOV, control
rotation, exact mouse scaling and third-person restoration unchanged. It does not change
the sword mesh, animation, targeting, collision or hit logic.

Project Settings > Plugins > Larpsouls Camera Lab > First Person:
adjust pullback from 0–30 cm and eye offset independently. 0 restores the old placement.
Re-enter first person after editing. The positive pullback is projected within an
inset player capsule when the root is a standard ACharacter capsule. This provides
an 8 cm clearance (or half of the radius on very small capsules) for the eye point
against the pawn's collision boundary; it cannot guarantee animated body/neck or
near-plane mesh clipping. Generic pawn roots retain the bounded 200 cm offset.
The placeholder mannequin head remains hidden as before. Keep the viewpoint small
and geometrically honest rather than enlarging the sword unnaturally.

## Portable checks

With a C++17+ compiler from the repository root:
```sh
c++ -std=c++17 -Wall -Wextra -Werror Plugins/LarpsoulsCameraLab/Tests/CameraFramingTests.cpp -o /tmp/camera-framing-tests
/tmp/camera-framing-tests
```
The tests check the actual geometry helper invoked by Unreal, custom anchors, rollback,
range bounds and inset capsule placement. Build and playtest in UE 5.9 before declaring
the view visually fixed. In the arena, press V and check sword visibility at idle,
walk/sprint, attack, charge and release, looking horizontally and down; check
walls/corners/crouched or constrained poses if available, neck/body artifacts, V restoration,
death/respawn and the previously accepted mouse sensitivity. Use the log of the
effective eye offset and FOV to verify local settings. The v5 sword locomotion posture
and its motion path are still separate from the camera placement.
