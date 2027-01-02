# Shared experimental sword reach

The Experimental / Sword Hitbox settings apply equally to the local player
and native armed enemies, including Ashen Warden. Defaults 1.20 reach and
6.5cm radius; original 1.00 and 5cm. Reach scales the actual sampled blade
base-to-tip segment, not attack time or damage. Radius controls the swept
capsule thickness independently. Each attack snapshots geometry and hit
deduplication, active windows, wall tests, parry/held block and sampled motion
remain unchanged. The enemy pursuit/commit and maximum reach increase by the
same physical extension, not a blanket body-distance multiplier. The visible
weapon mesh stays unchanged; the player trail shows the extended swept path.
The charged wave uses its unchanged separate width and travel. Sword-on-sword
contact/constraints are explicitly research-only and untouched.
