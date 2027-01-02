# Ordinary hit reaction timing
Stock BP_CombatCharacter and BP_CombatEnemy contain the documented half-weight
partial skeletal ragdoll with disabled pelvis, reset on landing. It is not
an ordinary hurt montage. The native adapter observes a real nonfatal HP
decrease and the partial-ragdoll signature; then fades physics blend weight
to zero using the selected HitReactionMS (default 180, 60–600 ms). Each actual
hit snapshots that setting. Upon expiry, simulation is only reset when the
character is grounded, partial and alive. Airborne launch and momentum are
never changed. Full ragdoll, death, attack/evade/control flags, hitmontages and
perfect-parry stagger timer are untouched. If the stock landing reset wins
first, the native adapter simply relinquishes the reaction. Fallback stock
enemies and armed enemies both participate; no asset modifications.

Perfect parry: confirmed zero-damage armed-enemy contact starts a distinct
upper-body half-weight reaction, without damage or capsule movement. The
visual fade snapshots the existing configurable parry stun duration; ordinary
hits during that stagger do not shorten it. Death/full ragdoll and airborne
reset safeguards remain. No new sword-on-sword contact behavior.
