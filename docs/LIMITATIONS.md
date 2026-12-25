# Known limitations

- **Not yet tried on a headset.** Menu layout, overlay position and the enlarged cut numbers are the likeliest to need adjusting.
- **Whole-number multiplier on the game's HUD.** The game's display takes whole numbers, so 1.5 shows as 2. The live overlay shows the exact value, and scoring uses it.
- **Angles above 100° before and 60° after the cut** are measured by this mod, because the game stops counting there. The same 0.4-second window applies. Below those limits the game's own rating is used.
- **Arc heads** are scored up to 0.4 seconds after the cut if a profile scores their swing, because the game does not wait for it. The number flying off those notes can be lower than the points finally given.
- **Following an arc** gives no points, as in the normal game. There is no event for it that the mod could score.
- **Other mods' counters** that calculate the score themselves show normal-game values.
- **The rank** (SS, S, A…) compares your score with the best possible score under your rules for the notes played so far.
- **Total score** stops at 1,000,000,000, because the game stores scores as 32-bit numbers.
- **Negative totals** are not possible; penalties stop at 0.
