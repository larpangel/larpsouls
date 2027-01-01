# Directional dodge experiment

The optional LarpsoulsDodge runtime plugin is off by default. It targets the first local character in standalone play and PIE. It is independent of Camera Lab. No template assets or input mappings were edited.

After building the plugin with a supported UE 5.9 toolchain, enable Larpsouls Dodge in Edit > Plugins and restart. Tune it under Project Settings > Plugins > Larpsouls Dodge. Disable the plugin to restore the baseline.

Press Left Alt with movement for a directional burst, or with no input to backstep. The requested travel is 350 cm in 0.25 s, followed by 0.35 s before another dodge can start. Character Movement resolves obstacles and can alter actual distance. The direction is sampled once. Repeated presses during cooldown are discarded. An active montage blocks a dodge and an interruption keeps the cooldown. Attacks are still handled by the template. No invulnerability, damage hooks, animation, stamina cost or attack lockout is included.

## Validation

Run from the repository root in an x64 Visual Studio developer prompt.

    cl /std:c++17 /W4 /WX /EHsc /O2 /DNDEBUG Tools\Tests\DodgeClockTests.cpp /Fo"%TEMP%\DodgeClockTests.obj" /Fe"%TEMP%\DodgeClockTests.exe"
    "%TEMP%\DodgeClockTests.exe"

Standalone timing tests passed. UE compilation and all gameplay checks below remain pending. The installed VS 2022 17.9 and MSVC 14.39 are unsupported by the installed engine.

1. In Lvl_Combat, verify baseline movement, mouse, both attacks and an enemy interaction before enabling the plugin.
2. With the plugin enabled, test forward, lateral, diagonal and idle inputs. Confirm the camera stays oriented and idle goes backward. Check Left Alt with editor focus and any targeting mode.
3. Test stairs, walls and ledges. Confirm no wall traversal or airborne launch. Check motion ends cleanly at low and high frame rates.
4. Hold and spam the key. Confirm no queued dodge, then press again after 0.60 s. Check jump, mid-attack, hit reactions, pause, death and respawn.
5. Disable the plugin and verify the original combat inputs again.
