# Larpsouls Combat Lab (standalone, not connected to Unreal yet)

A small original, deterministic technique timeline. Its job is to let Angel compare the feel of a single sword move without committing to a copied Souls combat system, art, weapon class, or camera. These are design candidates, not final stats.

## Change the feel

Edit `techniques.csv`. Each row sets wind-up time, active hit window, recovery time, stamina cost, and an optional input-buffer window (all times in milliseconds). Three candidate versions of the same proposed move, Glasswake:

| Preset | Wind-up | Active | Recovery | Stamina |
|---|---:|---:|---:|---:|
| Swift | 180 ms | 90 ms | 240 ms | 12 |
| Measured | 280 ms | 100 ms | 330 ms | 18 |
| Heavy | 420 ms | 140 ms | 510 ms | 25 |

The working title is provisional. Visual idea: a thin light gathers on the blade only during wind-up, flashes at the active window, and leaves a faint trail during recovery. It is a **telegraph**, not a UI decoration or borrowed animation. The user decides which timings or entirely different mechanic to keep after real playtests.

## Run in a lightweight cloud/desktop shell

Requirements: C++17 compiler. No Unreal installation, assets, Python packages, network or paid services needed.

From repository root:

```sh
sh CombatLab/run-tests.sh
sh CombatLab/run-trace.sh Glasswake_Measured
```

Windows PowerShell, using a valid C++ compiler from a developer terminal:

```powershell
Set-Location CombatLab
cl /nologo /std:c++17 /EHsc /W4 /Iinclude tests\technique_test.cpp /Fe:technique_test.exe
.\technique_test.exe
```

For example, Measured opens its active window at 280 ms, closes at 380 ms and finishes recovery at 710 ms; after one use the default 100-point stamina pool contains 82 points. The CSV is easy to edit and invalid fields, duplicate names and impossible timings reject the entire input before use.

## What works

- Deterministic phase boundaries and elapsed time; no frame-by-frame decrement assumptions.
- Stamina debited once at action start; no hidden refund on cancellation. Regeneration only while ready, after a configurable delay and bounded by capacity.
- Optional one-input queue during the current recovery's final window; queued action pays only when it starts, and is discarded if unaffordable.
- One accepted hit per valid target per active window; no hits during wind-up/recovery, and the caller must validate collision/eligibility.
- Interrupts close active windows and clear queued input.
- Frame hitches emit crossed boundary events in order, but never grant retroactive hits.
- Tests include exact boundaries, invalid inputs, low stamina, cancellation, hit deduplication, 1,000 seeded random checks of equivalent elapsed-time partitions, and CSV validation.

## What does not yet work

No Unreal Blueprint, animation, collision, AI, dodge, damage handling, sound, mesh, HUD, or camera integration is implemented here. The first-/third-person camera candidate is separate and remains disabled pending the supported UE5.9 C++ toolchain. This library is an editable logic model, not a playable game build.
