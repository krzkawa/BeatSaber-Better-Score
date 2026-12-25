# Custom Scoring for Beat Saber on Quest

A mod for standalone Quest (not PC) that replaces the score calculation with one you design in the headset: swing angles, cut accuracy, combo and multipliers, penalties, note types, limits and your own formulas, stored in profiles.

**Status: builds and passes its automated tests. It has not been run on a headset yet.** See [what was and was not tested](docs/TESTING.md) before relying on it.

| | |
|---|---|
| Game | Beat Saber **1.45.3_30054** only ([why](docs/SUPPORTED_VERSIONS.md)) |
| Mod loader | Scotland2, installed by ModsBeforeFriday or a similar mod manager |
| Modes | Solo and Party. Campaign and multiplayer always keep the normal rules |

## Leaderboards

While custom scoring is switched on, no score is saved or submitted, not even with the Vanilla profile. This uses MetaCore's score-submission block, which BeatLeader also obeys, plus a second check of our own. If the block cannot be set, custom scoring refuses to start. Maps and results carry a **CUSTOM SCORING** mark.

The mod does not touch tracking, sabers, note detection, energy or timing.

## Documentation

- [Installing](docs/INSTALL.md)
- [Settings, profiles and files](docs/CONFIGURATION.md)
- [Formula reference](docs/FORMULAS.md)
- [Building](docs/BUILD.md)
- [Testing, with a headset checklist](docs/TESTING.md)
- [Known limitations](docs/LIMITATIONS.md)
- [Supported versions](docs/SUPPORTED_VERSIONS.md)

## Source layout

| Folder | Contents |
|---|---|
| `src/engine` | scoring, formulas and settings; no game code |
| `src/storage` | profiles and settings on disk; no game code |
| `src/game` | hooks and the bridge between game and engine |
| `src/ui` | menus, overlay, results mark |
| `tests` | tests that run on a PC, with a small model of the game |
