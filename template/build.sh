#!/usr/bin/env bash
# Builds the starter MOCCA panel: bin/mocca-template.exe
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
BIN="${MINGW_BIN:-/mnt/d/cheats/dependencies/llvm-mingw/bin}"
if [ -x "$BIN/x86_64-w64-mingw32-clang++" ]; then CXX="$BIN/x86_64-w64-mingw32-clang++"; else CXX="x86_64-w64-mingw32-clang++"; fi
OUT="$ROOT/obj"
mkdir -p "$OUT" "$ROOT/bin"
DEFS=(-DNDEBUG -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00)
WARN=(-Wno-unused-function -Wno-unused-variable -Wno-sign-compare -Wno-missing-field-initializers)
"$CXX" -std=c++17 -O2 "${DEFS[@]}" "${WARN[@]}" -municode -I"$ROOT/src" -c "$ROOT/src/main.cpp" -o "$OUT/main.o"
"$CXX" -municode -mwindows -static -o "$ROOT/bin/mocca-template.exe" "$OUT/main.o" -lgdi32 -luser32 -lkernel32 -lgdiplus -lole32 -lshell32
ls -la "$ROOT/bin"
