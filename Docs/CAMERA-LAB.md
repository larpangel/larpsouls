# Camera Lab / first-person comparison

Optional native plugin; does not edit Epic's template Blueprints, combat inputs, or maps. When enabled it starts in the original third-person camera. Press V to switch into a simple eye-level camera, then V again to restore the original view. The temporary first-person view hides the local mannequin body; realistic first-person arms, weapon animation, collision/occlusion and cinematic effects are intentionally deferred. Existing combat remains the same for an honest comparison.

Project Settings > Plugins > Larpsouls Camera Lab exposes toggle key, eye offset, FOV, mesh hiding and enable flag. These are experimental and editable. Plugin starts disabled until the local build has passed.

Smoke test in Lvl_Combat: move and attack, toggle V, look and attack again, toggle back, confirm the original camera and mannequin restore. Repeat with lock-on, death/respawn, and leaving PIE. Report camera clipping/readability separately from attack balance. No change to damage, targeting, stamina or dodge yet.

## Local validation and activation status
The source is saved as an optional runtime plugin and the Blueprint template remains untouched. The project descriptor deliberately does not enable it yet. Build invocation used the exact installed UE5.9 bundled .NET 10 and limited parallel actions to two, but UnrealBuildTool rejected the installed Visual Studio 2022 17.9 toolchain before compilation. It requires a supported VS 17.14+ installation and the appropriate MSVC x64/x86 build tools (UBT preferred v14.50). No update or purchase was performed. Use a supported compiler and repeat the plugin build; enable only once it compiles, then smoke test in the existing arena. Do not claim that V works yet.
