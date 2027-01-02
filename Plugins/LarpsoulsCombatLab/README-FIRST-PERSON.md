# First-person sword visibility (native template pose-copy, v7 fallback)

## Preferred: Epic-authored first-person body and actual grip

UE 5.9 First Person template uses a second owner-only mannequin and prebuilt
animation Blueprint. Install the engine-local `ABP_FP_Copy` and `CtrlRig_FPWarp`
using the project's local installer; these assets must not be published. The
asset paths were verified from the installed 5.9 template, and the exact animation
class is `/Game/FirstPerson/Anims/ABP_FP_Copy.ABP_FP_Copy_C`. See Epic's
[First Person template](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-template-in-unreal-engine)
and [C++ first-person mesh setup](https://dev.epicgames.com/documentation/en-us/unreal-engine/coder-04-adding-a-firstperson-camera-mesh-and-animation).

From FPP only, duplicate the player's existing Manny/Quinn mesh, attach it to
the real mesh with identity relative transform, and run the template AnimBP.
Require exact skeleton compatibility and the existing hand socket. The source
mesh's authored animation remains the only source of game motion. The template
Control Rig adjusts the copied pose for first person; the head is owner-hidden on
the duplicate. The visual sword is attached to this copy's actual hand with the
same source sword relative transform and materials. No synthetic pose, separate
attack clock or second hitbox. The copy is destroyed returning to third person.

`bUseFirstPersonPoseCopy` defaults true; missing/incompatible class, registration,
anim instance or socket falls back to v7 (below). Verify runtime log `template FP
pose-copy active` and inspect both FPP and TPP. The duplicate is tagged FirstPerson
and uses `FirstPersonCopyDepthScale=.60` (0.4–1.0) to avoid the very small .25 depth
scale clipping arms close to the camera. The original FPP camera scale/FOV are
restored on release; world FOV, raw aim and stable capsule camera remain unchanged.
Test neck/torso visibility because source template camera geometry differs from
Larpsouls. If necessary tune `FirstPersonCopyMeshOffset` (source mesh-local cm,
zero by default, bounded 25 cm) only on the duplicate; never reposition source
bones or world sword.

In-game size now uniformly changes first-person weapon/body projection (not
independent sword geometry) and right/down shift the whole copy modestly around
defaults; actual grip stays exact. Motion slider applies only to the fallback;
native animation motion is authored. At defaults these sliders don't change the
native copy placement/FOV. No local template binary is committed.

Check the real pose copy output and matching grip at idle, walk/run/turn/charge,
normal/skill slash, looking up/down, near walls, V mid-swing and death/respawn.
Expect no full-body owner clipping, no disconnected floating sword, no duplicate
visuals, and identical TPP/hit authority. Native UE build and visual acceptance
are required, not inferred from portable fallback projection tests.

## Fallback: sword-only v7

The old first-person camera rendered the same full-body mannequin and hand-attached
world sword used in third person. The authored v6 animations are deliberately not
designed around the first-person frustum and the body could cover the camera.

The new camera marks a dedicated first-person presentation mode and owner-hides the
entire local mannequin (restores previous visibility on V, possession change or
deinitialization). The world sword stays on the evaluated hand, with its exact
transform, timing, collision, hits and trail geometry unchanged. A separate
owner-only non-colliding visual component displays that same sword asset in camera
space, mirrors the source's real blade material/MID, and hides the world sword and
world-space trail only for the local first-person view. Third person restores both.
There is no additional attack clock, trace, damage, targeting, or trail authority.

The viewmodel is sampled after pose updates. Its grip and orientation follow
actual root-relative authored sword motion relative to a slowly recentered calm
pose; the reference is frozen during accepted attack/charge. The rest grip is
frustum-fitted, but active sword motion can naturally leave the screen. A
continuous quaternion follow avoids the orientation snapping Angel observed
in the first prototype. This is a readable local
camera-space representation, not exact world hit geometry; no arms yet. Real hit
decisions remain on the actual full-body sword. Root motion and actor turn are
removed from the cosmetic pose delta. UE's first-person primitive rendering
settings shrink depth relative to the camera without altering scene FOV or aim.
See Epic's [first-person rendering guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-rendering).
The world geometry and animation can still require visual tuning near walls;
clip-free rendering is not assumed until tested in the actual arena.

**Editable DeveloperSettings** (re-enter FPP for camera setting changes):
- Camera Lab: bUseFirstPersonPresentation (true; false restores legacy behavior),
  FirstPersonWeaponFOV (90, 60–120), FirstPersonWeaponDepthScale (.25, .22–.5).
  World FirstPersonFOV and sensitivity are unchanged.
- Sword Visual: FirstPersonViewOffset (80,30,-29) cm,
  FirstPersonViewDirection (.55,-.30,.78), FirstPersonViewMeshScale (.72, .4–1),
  FirstPersonMotionWeight (.75, 0–1). Existing legacy ViewOffset/Rotation/Scale
  values are not consulted, so old configuration cannot defeat the repair.
- The in-game Experimental / First Person Sword section now controls effective
  size, motion amount, right offset and down offset. Apply saves these settings
  and the viewmodel reads them on its next frame. Advanced developer framing
  depth (X), direction, camera weapon FOV and depth scale remain editable.

Portable projection checks (C++17+):
```sh
c++ -std=c++17 -Wall -Wextra -Werror Plugins/LarpsoulsCombatLab/Tests/ViewmodelFramingTests.cpp -o /tmp/ls-viewmodel-tests
/tmp/ls-viewmodel-tests
```

UE 5.9 validation required: in arena, V from TPP into FPP at settled idle, walking,
sprint, turning, looking up/down, charge and release; ensure blade/hilt visible
without torso or neck clipping, and no doubled sword/trail. Check near walls,
low-FPS animations, V during swing, focus loss, death/respawn, and return TPP.
Confirm damage and target hit logs agree with the real world sword, and the
previous accepted raw mouse sensitivity remains intact. The single local
character's evaluated bones stay refreshed during the arena bridge lifetime
so the owner-hidden body cannot freeze hand animation; original option restored
on shutdown. No local assets or licensed binaries are part of this change.
