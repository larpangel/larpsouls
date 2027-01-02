# Long-term combat engineering roadmap

Angel's direction (2027-01-02): eventually make animated melee blades interact
physically with other blades, and stop or react to bodies rather than visually
passing through. This is a future milestone, not part of v7.

Work toward a virtual game contact model with relative-pose continuous collision,
contact time and normal, weapon clash/deflection, deterministic contact resolution,
animation pose correction and recovery transitions, and controlled numerical
stability at different frame rates. Establish toy interactive tests before
replacing the current authoritative per-swing hit system. Keep gameplay tunable
and distinguish cosmetic animation from validated collision. Angel wants to
participate in the mathematics and design. Do not promise full physical
simulation from the existing sweep-only prototype.

## Offhand equipment

Angel wants the empty left arm hidden in first person, but visible when
holding an offhand item. v8 hides the local presentation copy's left upper-arm
bone subtree by default, leaving the actual animated body and TPP unchanged.
A presentation-only SetOffhandEquipped(bool) hook lets future equipment
state reveal the arm for shields, torches, dual-wielding, or other held
objects. No equipment slots, item effects, or offhand combat are yet implemented.
