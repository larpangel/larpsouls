# Larpsouls development guide

## Design direction
- Third-person real-time Soulslike combat with an eventual optional first-person camera.
- Prioritize readable telegraphs, deliberate attacks, responsive controls, interesting recovery windows and fair fights over a large map or flashy effects.
- Minimal HUD. Make the world communicate as much as possible through geometry, lighting, motion and audio.
- Dark fairy-tale atmosphere and original characters, environments and narrative. Use temporary, replaceable assets; don't copy another game's actual assets, dialogue, music or levels.
- Start with one small playable encounter. Do not build a sprawling world before core combat works.

## Technical baseline
- Unreal Engine 5.9.0, Blueprint Third Person / Combat variant. Add C++ only when a concrete feature or test justifies it.
- Expected combat level: /Game/Variant_Combat/Lvl_Combat. Verify map/game mode from the editor, not just filenames.
- Laptop-friendly graphics first: scalable preset, hardware ray tracing off. Do not launch multiple Unreal instances. Avoid prolonged shader compilation under severe memory pressure; close the editor safely and defer GPU-heavy work when necessary.
- Keep Blueprint assets small and modular; use data-driven tuning for attacks and enemy behavior. Expose tuning variables rather than hard-code numbers.
- Treat Epic example assets as Epic-licensed; maintain provenance for any new asset. Do not publish private files, credentials, caches, or unlicensed third-party content.

## Workflow
- Read current project files and recent commits before editing. Make small, reviewable branches with a clear changelog.
- Respect existing assets and user edits. Never regenerate or overwrite modified Blueprints blindly; verify dependencies.
- Check Git LFS before staging binary Unreal assets; do not upload paid storage or incur charges without the owner's approval.
- Verify each change in the entry point the player uses (Play in Editor, appropriate map and input). If the editor, toolchain or actual test is unavailable, state what remains unverified.
- Keep Saved, Intermediate, DerivedDataCache, Binaries and machine-specific settings out of commits.

## First task
Get the template's combat map playable. Confirm WASD/mouse, attack, targeting and a basic enemy interaction. Then implement a view toggle and dodge independently; do not claim they work before a real playtest.
