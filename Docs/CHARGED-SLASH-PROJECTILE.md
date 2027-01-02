# Charged crescent projectile

The player emits one translucent cyan crescent from an accepted charged skill, using two adjacent actual active blade poses at the middle of the authored active interval. The midpoint movement defines the visual crescent's transverse axis only. Center and velocity are precisely aligned with the deprojected screen-center crosshair ray in FPP and TPP, preserving aim pitch and removing shoulder-camera parallax. Flight uses the already-local additive sword trail material; source only, no new asset.

- Speed 1,700 cm/s, lifetime 0.52 s, maximum distance 884 cm.
- 178 cm crescent, 28 cm forward bow. 13 overlapping sphere sweeps (10 cm radius) cover the visible arc, checked against actual current collision targets.
- Both Visibility and Pawn channels reject scenery at launch and during flight; earliest obstruction across arc stops the projectile; no damage behind that obstruction.
- Damage uses the existing sword adapter and original skill damage. A cast-local shared ledger prevents physical blade damage and ranged damage applying twice to the same target, even across montage recovery.
- Invalid material/geometry, unavailable owner, discontinuity/hitch or explicit input/control flush fail closed. Projectile lifetime is independent of an ordinary montage end.

Portable checks: `CombatLab/tests/charged_slash_test.cpp` exercises forward and lateral orientation, degenerate input, overlap spacing, wall ordering and distance consistency from 15â€“240 fps.

Native acceptance: visible release and travel in both camera perspectives; yaw and aim pitch; actual damage against a target outside blade reach; one hit to overlapping blade/projectile target; no hit through wall; flight disappears quickly and does not survive control loss/respawn. Check `charged slash projectile launched` and `charged projectile hit` in logs.
