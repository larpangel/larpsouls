# Adaptive guard: three-stage defense

Experimental continuation of 7a66cf5. Existing stable baseline and AliceGPT branch untouched.

- Holding RMB chooses the nearest **living, visible, committed, unspent attacker** in the player's existing facing cone. Idle foes do not attract the guard. The existing A/B and medium authored clips forecast up to 140 ms of future virtual motion, anchored to the evaluated enemy grip; if unavailable the current grip guides the pose. The player arm IK receives a bounded 22-unit translation and 20-degree orientation step, interpolated into the existing guard pose. This only guides the visible animation; it does not grant damage immunity or cause a contact.
- Measure actual world sword trajectories over the shared frame using the existing tapered/round solver. Only confirmed closing steel contact authorizes defense: timed -> perfect parry and existing stagger; later held guard -> steel intercept / blade bind if enabled. Earlier valid body hit still wins over later steel; if no confirmed steel contact exists, RMB body contact is an ordinary reduced-damage block, never a free timed body parry. Existing facing, stamina, one-perfect-per-press and obstruction checks apply.
- The blade bind can disengage with fresh movement keys. If a target is invalid, out of range, idle, hidden, or the guard is released, the IK fades out.
- `ls.AdaptiveGuard 0` restores previous defense rules and disables guidance. `ls.BladeBind 0` restores immediate steel response. Debug mode `ls.SteelClash 3` draws a blue future guard station and logs actual measured contacts separately. No prediction can authorize hit or parry.
- Body cut grades still scale confirmed melee damage. Other opponents can attack during the guard; it is not target-lock invulnerability.

## Verified in cloud
GCC C++17 strict: 310,018 portable checks (60,000 nearest-threat order permutations; 100,000 bounded translation checks; 100,000 timing/order checks; 50,000 virtual segment gap comparisons; 12 authorization and 6 fixed defense state checks). This validates selection and mathematical guards, not in-engine pose reach, contact timing, animation appearance, input handling, or native UE link. Earlier initial-overlap and cross-actor arbitration limitations remain. Test one-on-one normal timing, late contact bind and body fallback, multiple attackers, up/down aim, both cameras, obstruction, slow motion and cancellation. Confirm actual steel logs; do not count blue forecasts as hits.

User is away. No laptop run or changes; pending full UE validation.
