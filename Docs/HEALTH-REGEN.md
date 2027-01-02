# Passive player health regeneration

Standalone arena only, for the possessed local stock player pawn. Default
0.25 HP per simulation second after four seconds outside combat. Settings:
Health regeneration per second (0–2, zero disables) and delay (0–15s).
Accepted player sword/projectile dispatch and validated incoming sword
contact call NoteCombat (including a perfect defense); stock AnyDamage
multicast and actual HP-loss observations provide fallback. Unrelated
engine damage can conservatively postpone regeneration; nothing heals enemies.

Regeneration writes only the real reflected CurrentHP field capped by
MaxHP/MaxHealth; no independent health pool, HUD animation reads actual HP.
Dead/missing/invalid players never heal; new possession has a new delay.
Carry conserves fractional regeneration for integer health, and compensates
floating-point quantization. No paused/offline accumulation. Portable tests
exercise delay, combat reset, cap, death, disabled setting, and integral
and floating point accumulation.
