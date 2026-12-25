# Supported versions

**Beat Saber for Quest 1.45.3_30054.** On any other version the mod changes nothing and says so in its menu.

A Quest mod is compiled against the exact layout of one game version, so one build cannot cover several.

- **1.47.0_38915** is newer, but when this was made only a handful of mods existed for it. BSML, which draws the menus, was not among them, and neither were published game headers.
- **1.40.8_7379** is older and widely modded, but uses an earlier generation of the hook library and headers. It would need its own port of `src/game` and `src/ui`; the engine would not change.

| Dependency | Built with | Accepted |
|---|---|---|
| beatsaber-hook | 9.4.3 | ^9.4.3 |
| bs-cordl (game headers, build only) | 4503.0.0 | |
| custom-types | 0.21.2 | ^0.21.2 |
| BSML | 0.6.8 | ^0.6.8 |
| MetaCore | 2.0.6 | ^2.0.6 |
| MetaCoreBS | 1.0.2 | ^1.0.2 |
| Paper | 4.8.0 | ^4.8.0 |
| Flamingo | 1.3.1 | ^1.3.1 |
| Scotland2 | 0.1.7 | from the mod manager |

## Moving to another version

Change the `bs-cordl` range in `qpm.json`, `packageVersion` in `mod.template.json` and `SUPPORTED_GAME_VERSION` in `CMakeLists.txt`, then build. Compile errors show what the game changed. Afterwards run the headset checklist with the debug log on.
