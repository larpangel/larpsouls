# Source-only development branch

This branch contains original renderer-profile tools, the optional uncompiled Camera Lab candidate, and a standalone, tested CombatLab timeline and editable preset table. It intentionally excludes Unreal template assets, project-specific generated configuration, the project descriptor, caches, credentials, and creative reference images. It is not a standalone playable Unreal checkout.

Run `sh CombatLab/run-tests.sh` and `sh CombatLab/run-trace.sh Glasswake_Measured` using a C++17 compiler. The cloud suite passed 1,055 checks; no Unreal integration, camera test or actual combat gameplay is claimed. See CombatLab/VALIDATION.md and Docs/COMBAT-INTEGRATION.md. The complete local game remains on Angel's laptop, and its original Combat template remains playable. Camera Lab still requires a supported Visual Studio compiler before enabling it. Public binary synchronization is separate; check LFS quota/cost and applicable asset terms first.
