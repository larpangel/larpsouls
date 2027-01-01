# Larpsouls

An independent experimental 3D Soulslike prototype, focused on responsive melee combat, oppressive atmosphere, environmental storytelling and a minimal interface.

## Current state

The initial project was created locally in Unreal Engine 5.9.0 using the Third Person / Combat variant (Blueprint, Desktop, Scalable). Its assets are not yet synchronized to this repository. The original template combat map has been playtested locally. The optional source-only systems require compilation and input/collision validation.

## First playable milestone

1. Open the project at a laptop-friendly graphics preset and verify the Combat map.
2. Verify movement, camera, targeting, combat combos and a basic enemy against the template.
3. Add a switchable first-/third-person camera and a dodge with a clearly defined recovery window.
4. Add an interchangeable placeholder longsword and minimal health/stamina display.
5. Make a small original encounter space; verify one complete encounter before expanding the world.

## Development

Use Unreal Engine 5.9.0 and Git LFS. Keep generated files (Saved, Intermediate, Binaries, DerivedDataCache) out of commits. Track Unreal packages with LFS. Use small feature branches and record editor tests in the pull request. Avoid importing unlicensed third-party sprites, models, music, game files or other assets. Any use of Epic template examples remains governed by the applicable [Unreal Engine EULA](https://www.unrealengine.com/eula/unrealengine).

No playable build or assets from another game are included in this initial documentation commit.

## Integrated movement experiment

[Directional dodge and playtest checklist](Docs/DODGE.md) and [shared development handoff](https://github.com/larpangel/larpsouls/issues/1). The reconciled component remains disabled pending build and gameplay testing. All contributors should use this issue to claim work, share commits and record tests.
