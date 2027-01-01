# Settings Lab / CS2-style mouse matching

The optional Settings Lab plugin provides a native UMG menu candidate and Blueprint-callable options functions. It is **disabled by default**, and has not been compiled with UE5.9 or opened in the actual arena. Existing input bindings are unchanged.

The separate `settings.html` and `calculator.js` form an original dark, minimal browser mock. It lets Angel review the sliders, numeric entries and live calculation on any browser without running Unreal. Applying changes stores draft preferences locally in that browser only; it never touches the real game or chooses a rendering setup automatically.

## Sensitivity convention

With the reference default CS-style yaw coefficient 0.022 degrees per count per sensitivity unit:

```
CS2 eDPI = CS2 sensitivity × reference DPI
target cm/360° = 360 × 2.54 / (CS2 sensitivity × m_yaw × reference DPI)
target UE yaw degrees/count = CS2 sensitivity × m_yaw × reference DPI / actual UE DPI
target UE pitch degrees/count = CS2 sensitivity × m_pitch × reference DPI / actual UE DPI
UE additional scalar = desired degrees/count / measured UE baseline degrees/count
```

Programmer-facing input values use signed axis deltas; normalize axis signs first, apply inversion once, and do not multiply per-frame accumulated mouse counts by DeltaSeconds. Horizontal and vertical calibration are separate. Example: CS2 sensitivity 1.00 at 800 DPI and 0.022 yaw yields **51.95 cm/360°**. CS2 2.00 at 400 DPI is the same physical turn distance; if the actual mouse runs at 800 DPI the target scalar is normalized accordingly.

Valve's [published Source SDK reference](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/in_mouse.cpp) establishes the historic 0.022 coefficient. It is not CS2's source code: verify the actual CS2 console m_yaw/m_pitch values before declaring physical parity. The settings expose advanced coefficients, reference/actual DPI, numeric sensitivity, FOV and invert Y. The common default is a starting assumption, not a hidden constant for user preferences.

## UE wiring gate (requires laptop and supported compiler)

- Verify the stock Combat Enhanced Input mapping and sensitivity chain before changing it. Epic documents the [input modifier pipeline](https://dev.epicgames.com/documentation/en-us/unreal-engine/input-overview-in-unreal-engine) and [mouse smoothing, FOV scaling and legacy input scales](https://dev.epicgames.com/documentation/en-us/unreal-engine/input-settings-in-the-unreal-engine-project-settings).
- For only the mouse look action, remove or account for pre-existing scalars, smoothing, FOV scaling and legacy controller scale; leave gamepad/key input and combat alone. Do not map raw count deltas if the incoming stream is already processed by unknown modifiers. Choose clean raw count mapping or the measured-baseline multiplier path, never both.
- Validate on a physical swipe: reference CS2 hipfire yaw and pitch (unscoped, same DPI), then in Larpsouls without lock-on measure control rotation over known count totals or a measured mousepad distance. Use multiple sensitivities and frame rates, both POVs, and confirm 360° within measurement tolerance. Lock-on aiming and scoped/monitor-distance sensitivity are separate decisions.
- FOV does not change angular cm/360. Perceived screen-space speed can still differ when FOV/aspect ratio or camera smoothing differs.
- After compilation instantiate the native Settings widget from a separate test menu, wire Escape, pause/focus restoration and input mode deliberately (no duplicate hotkeys), check Apply/Reset and persistence after reopen. FOV/render profile are preferences until separately wired. Never turn Cinematic on automatically on the laptop.
- The new controls in `keybindings.json` are Angel's proposed bindings, not confirmed template input mappings. Ctrl sprint toggle; Shift evade; Q lock-on; V camera; Escape options. Crouch unresolved. Left-click standard attack; right-first hold both buttons to charge, release to use sword skill; right-only tap is an experimental parry request.

## Cloud tests

```sh
sh SettingsLab/run-tests.sh
node SettingsLab/tests/calculator.test.js
node SettingsLab/tests/menu_logic.test.js
sh CombatLab/run-charge-tests.sh
```

Portable C++ math passed 2,014 checks; the JS calculator passed 1,000 deterministic physical-turn cases and the menu event-model test passed sliders, validation, inversion, FOV independence and draft Apply/Reset. These are not real UMG or browser-rendering acceptance tests. The visual UI was designed responsively but the cloud browser executable was unavailable; the attempted file URL preview was blocked by browser policy. Do not claim an in-game 1:1 result until the raw-input calibration is measured.
