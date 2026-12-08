#!/usr/bin/env bash
# Relay's verifier: native + wasm32 from the rules source (sdk/wasm/build.sh).
# clock_stub.cpp satisfies the wasi-sdk libc++'s clock_time_get reference so the module imports
# nothing (the rules read no clocks; see the file).
set -euo pipefail
cd "$(dirname "$0")"
GAME_SRC="$PWD/../core/src/relay.cpp $PWD/spec_entry.cpp $PWD/clock_stub.cpp" GAME_INC="$PWD/../core/src" NAME=relay OUT=${OUT:-$PWD/out} \
    ../../../sdk/wasm/build.sh