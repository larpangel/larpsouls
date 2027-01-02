# Experimental movement tuning

Movement speed multiplier (0.5-2), sprint multiplier (1-2.5), sprint stamina per second (0-40), dash distance (100-700 cm), dash cost (0-40). Defaults retain 1x walk, 1.5x sprint, 10 stamina/s, 350 cm, 14 stamina. Walk speed scales unmodified template speed, not last frame's output. Sprint retains established charge/slash/stamina gates. Dash snapshots distance and stamina cost on press; same collision-aware character movement, normalized direction, 250 ms duration and 350 ms recovery. No extra iframe or teleport.
