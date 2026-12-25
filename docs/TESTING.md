# Testing

## Done automatically

`./scripts/test.sh` runs 65 tests with memory and undefined-behaviour checks on:

| Area | What is checked |
|---|---|
| Vanilla | 600,000 random cuts over 6 note definitions, and 200 random maps, against a separately written version of the normal rules |
| Swing and cut | minimum, maximum and required angles, angles past the normal limit, all 9 directions, centre and edge cuts |
| Combo and events | multiplier steps, thresholds, every penalty, misses, bad cuts, bombs, walls, chains, arcs |
| Extremes | 3,000 random or extreme configurations with invalid inputs; totals stay finite and in range |
| Formulas | precedence, every kind of error, 300,000 random texts, division by zero |
| Files | every setting survives a restart, damaged and hostile files, import and export |
| Game integration | the real `src/game` code against a **model** of the game: 100 random maps give the same score, combo and multiplier as without the mod; submission blocking; refusal in other modes; restart; results |
| Speed | a 100,000-note map with formulas; a few microseconds per note on a PC |

Also checked: the library links with no missing symbols, against the released files of every dependency; every hooked method exists in the 1.45.3 headers, is long enough to hook and shares its code with no other method.

The model follows the publicly known behaviour of the game. It cannot prove that the game behaves the same.

## Not done

Nothing has run on a Quest. Menus, overlay, hooks in the real game, frame rate and comfort are untested.

## Headset checklist

Start with *Advanced → Debug log* on. The log is `CustomScoring.log` in `/sdcard/ModData/com.beatgames.beatsaber/logs2/`.

1. The game starts, the log says "All 13 hooks installed", and the menu opens with all 7 pages.
2. **Vanilla profile**: play a map with arcs and chains. The log must contain no "Vanilla reference mismatch", and the overlay's total must equal its "normal game" value throughout.
3. Miss notes, make bad cuts, hit a bomb and stand in a wall; repeat the comparison.
4. **Swing profile**: small and large swings give clearly different points, and numbers above 115 on cuts are readable.
5. Edit a formula with the keypad, enter a broken one (it must not be accepted), save, restart the game, and check it is still there.
6. Create, rename, duplicate, export, import and delete a profile.
7. Finish, fail, quit and restart maps. The mark disappears when leaving, and results show CUSTOM SCORING without a high-score banner.
8. With custom scoring on, check that neither the local high score nor BeatLeader receives the score. Switch it off and check that both do again.
9. Campaign and multiplayer: normal scoring, with a red notice if custom scoring is on.
10. Play a long, dense map and compare the frame rate with the mod removed.
