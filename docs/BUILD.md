# Building

Needs Linux or macOS with CMake 3.21+, Ninja, Python 3, a C++20 compiler, [QPM](https://github.com/QuestPackageManager/QPM.CLI) 1.5.9 and Android NDK r29 (29.0.14206865).

```bash
export ANDROID_NDK_HOME=/path/to/android-ndk-r29
```

```bash
./scripts/package.sh
```

That restores dependencies, runs the tests, builds the ARM64 library and writes `CustomScoring.qmod`. The library with full symbols, for reading crash logs, is in `build/debug/`.

Separate steps:

| Command | Purpose |
|---|---|
| `qpm restore` | download headers and libraries into `extern/` |
| `./scripts/test.sh` | tests only; no NDK or headset needed |
| `./scripts/docs.sh` | regenerate the tables in `docs/` after changing settings or formula functions |

## Building on GitHub

The **Build** workflow does the same on every push. To start it by hand, open **Actions → Build → Run workflow**. Each finished run has `CustomScoring.qmod` under **Artifacts**, and the library with full symbols as `debug-symbols`. Downloading needs a GitHub login.

## Adding a setting

Add a member to `Config` in `src/engine/config.hpp` and a row to `build()` in `config.cpp`. The menu, files, range checks and documentation follow from that row. Then use the member in `scoring.cpp` and add a test.
