# Parry handoff for the playable arena

Portable prototype only. No bindings, damage hooks or changes to Unreal. Include
`CombatLab/ParryRules.h` with the repo root and `CombatLab/include` on the include
path. Keep one `larpsouls::combat::ParrySession` per defender with its existing
`Timeline`. Use simulation milliseconds throughout.

## One owner for input and stamina

1. Handle the existing `ChargeInput` result where the technique component emits
   `OnParryRequested`. Use the actual release intent once, at `Timeline::now()`.
   The existing router owns tap length, chord cancellation and release lockout.
   Process tied downs right first. Left first stays a normal attack. Do not bind
   another button or interpret a charge release as a tap.
2. Fill `ParryGate` from current authority. Require a living, controlled pawn with
   gameplay focus and permission to act. Include normal attacks, active sword
   montage and template attack state, pending/active charge and evade recovery.
   Call `start` synchronously. First accepted action wins. While `busy`, reject
   normal, charge, technique and evade starts before any spend or animation.
   Keep feeding releases, cancel held mouse edges through the router and never
   queue a tap across another action. Disarm pending taps when evade wins.
3. Only a successful start spends shared stamina via `try_spend_external`.
   No second debit or refund. The trial preset is 60 ms startup, 140 ms active,
   300 ms recovery and 10 points. Expose all four when wiring the host. Startup
   and recovery may be zero. Active must be positive. Changes apply next start.
   At time T, the preset accepts contacts in [T+60,T+200) and frees input at
   T+500, including after a successful parry or interrupt.

## One incoming contact

Before applying damage, impulse or stagger, validate an actual incoming contact
on the defender. The current outgoing blade sweep and preview cue cannot do this.
Reject dead, self, duplicate or obstructed contacts upstream. Deduplicate by
attacker, strike and defender even on success. Evaluate facing, parry range and
unobstructed path at impact using authoritative geometry. Never backfill a hit
from a skipped window. Supply a nonzero attacker ID and the current timestamp.

Call `consume` in stable contact order. True suppresses only this hit and closes
the window. False grants no protection. Process otherwise valid damage normally.
A failed geometry check never spends the window. If damage causes stagger,
interrupt immediately. No automatic counter, global immunity or remote effect.

On focus loss, menu, stun, death or forced action call `interrupt()` and cancel
the router. Flush held input before rearming. Keep the same clock through
recovery. Only `reset()` for a new pawn/session after discarding old events.
It clears the parry state without changing stamina.

## Native validation pending

From the repository root in an x64 Visual Studio developer prompt:

```bat
cl /std:c++17 /EHsc /W4 /WX /O2 /I. /ICombatLab\include Tools\Tests\ParryRulesTests.cpp /Fo"%TEMP%\ParryRulesTests.obj" /Fe"%TEMP%\ParryRulesTests.exe"
"%TEMP%\ParryRulesTests.exe"
```

In PIE verify simultaneous inputs, a wall between actors, two attackers in one
frame, focus loss mid-startup and respawn. Confirm only one stamina debit and
no damage or impulse for the single parried contact.
