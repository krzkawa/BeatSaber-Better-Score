#!/usr/bin/env bash
# Restores dependencies, runs the tests, builds the library and writes CustomScoring.qmod.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to an NDK r29 folder}"
qpm restore
./scripts/test.sh
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo .
ninja -C build
qpm qmod manifest
rm -f CustomScoring.qmod
python3 - <<'PY'
import json, zipfile
manifest = json.load(open("mod.json"))
assert manifest["lateModFiles"] == ["libcustomscoring.so"], manifest["lateModFiles"]
assert manifest["packageVersion"] and manifest["dependencies"]
with zipfile.ZipFile("CustomScoring.qmod", "w", zipfile.ZIP_DEFLATED) as z:
    z.write("mod.json")
    z.write(manifest["coverImage"])
    for name in manifest["lateModFiles"]:
        z.write(f"build/{name}", name)
print("CustomScoring.qmod:", ", ".join(i.filename for i in zipfile.ZipFile("CustomScoring.qmod").infolist()))
PY
