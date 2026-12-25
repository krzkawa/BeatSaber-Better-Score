#!/usr/bin/env bash
# Builds and runs the engine tests on a PC. No headset or NDK needed. Needs extern/ from `qpm restore`.
set -euo pipefail
cd "$(dirname "$0")/.."
CXX="${CXX:-g++}"
FLAGS=(-std=c++20 -O1 -g -Wall -Wextra -Wno-misleading-indentation -fsanitize=address,undefined -fno-sanitize-recover=undefined -isystem extern/includes)
mkdir -p build-tests
sources=(src/engine/formula.cpp src/engine/config.cpp src/engine/scoring.cpp src/engine/swing_measure.cpp src/engine/formula_edit.cpp src/storage/json.cpp src/storage/profile_store.cpp)
sources+=(src/game/capture.cpp src/game/session.cpp src/game/hooks.cpp)
tests=(test_formula test_scoring test_store test_input test_game)
# The gameplay code is compiled against a small model of the game: every game header resolves to that one file.
mock=build-tests/mock
mkdir -p "$mock"
{ echo main.hpp; grep -hoE '#include "[^"]+"' src/game/*.?pp | cut -d'"' -f2 | grep -E '^(GlobalNamespace|System|TMPro|UnityEngine|beatsaber-hook|metacore-bs|scotland2)/'; } | sort -u | while read -r header; do
    mkdir -p "$mock/$(dirname "$header")"
    echo '#include "mock_game.hpp"' > "$mock/$header"
done
GAME_FLAGS=(-I"$mock" -Itests/mock -isystem extern/includes/fmt/fmt/include -DFMT_HEADER_ONLY -DMOD_ID='"CustomScoring"' -DSUPPORTED_GAME_VERSION='"1.45.3"' -DDATA_ROOT='"build-tests/data"')
build() { local extra=(); [[ $1 == src/game/* || $1 == tests/test_game.cpp ]] && extra=("${GAME_FLAGS[@]}")
    "$CXX" "${FLAGS[@]}" "${extra[@]}" -c "$1" -o "build-tests/$(basename "$1" .cpp).o"; }
pids=()
for f in "${sources[@]}" "${tests[@]/#/tests/}"; do [[ $f == *.cpp ]] || f="$f.cpp"; build "$f" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
engine=(); game=()
for f in "${sources[@]}"; do
    if [[ $f == src/game/* ]]; then game+=("build-tests/$(basename "$f" .cpp).o"); else engine+=("build-tests/$(basename "$f" .cpp).o"); fi
done
pids=()
for t in "${tests[@]}"; do
    ("$CXX" "${FLAGS[@]}" "build-tests/$t.o" "${engine[@]}" $([[ $t == test_game ]] && echo "${game[@]}") -o "build-tests/$t" && "build-tests/$t" > "build-tests/$t.log" 2>&1) & pids+=($!)
done
status=0
for i in "${!pids[@]}"; do wait "${pids[$i]}" || status=1; echo "== ${tests[$i]}"; cat "build-tests/${tests[$i]}.log" || true; done
exit $status
