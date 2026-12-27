#!/usr/bin/env bash
# Builds MOCCA for Maid Cafe Simulator:
#   bin/Mocca.dll  - in-process bridge (IL2CPP, MinHook, shared memory)
#   bin/Mocca.exe  - control panel (MOCCA UI)
# Needs llvm-mingw (clang) and the MinHook sources in vendor/minhook.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
BIN="${MINGW_BIN:-/mnt/d/cheats/dependencies/llvm-mingw/bin}"
if [ -x "$BIN/x86_64-w64-mingw32-clang++" ]; then
  CXX="$BIN/x86_64-w64-mingw32-clang++"
  CC="$BIN/x86_64-w64-mingw32-clang"
else
  CXX="x86_64-w64-mingw32-clang++"
  CC="x86_64-w64-mingw32-clang"
fi
MH="${MINHOOK_DIR:-$ROOT/../../vendor/minhook}"
UI="$ROOT/../../template/src"
OUT="$ROOT/obj"
mkdir -p "$OUT" "$ROOT/bin"
DEFS=(-DNDEBUG -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00)
WARN=(-Wno-unused-function -Wno-unused-variable -Wno-sign-compare -Wno-missing-field-initializers)

echo "[1/4] minhook"
for f in buffer hook trampoline; do
  "$CC" -std=c11 -O2 "${DEFS[@]}" "${WARN[@]}" -I"$MH/include" -c "$MH/src/$f.c" -o "$OUT/mh_$f.o" &
done
for f in hde32 hde64; do
  "$CC" -std=c11 -O2 "${DEFS[@]}" "${WARN[@]}" -I"$MH/include" -c "$MH/src/hde/$f.c" -o "$OUT/mh_$f.o" &
done
wait

echo "[2/4] trainer.cpp -> Mocca.dll"
"$CXX" -std=c++17 -O2 "${DEFS[@]}" "${WARN[@]}" -I"$MH/include" -I"$ROOT/src" -c "$ROOT/src/trainer.cpp" -o "$OUT/trainer.o"
"$CXX" -shared -static -o "$ROOT/bin/Mocca.dll" "$OUT/trainer.o" "$OUT"/mh_*.o -lpsapi

echo "[3/4] main.cpp -> Mocca.exe"
"$CXX" -std=c++17 -O2 "${DEFS[@]}" "${WARN[@]}" -municode -I"$UI" -I"$ROOT/src" -c "$ROOT/src/main.cpp" -o "$OUT/main.o"

echo "[4/4] link"
"$CXX" -municode -mwindows -static -o "$ROOT/bin/Mocca.exe" "$OUT/main.o" -lgdi32 -luser32 -lkernel32 -lgdiplus -lole32 -lshell32
ls -la "$ROOT/bin"
