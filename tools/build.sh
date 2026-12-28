#!/bin/sh
# build.sh <build dir>: configure if needed, then build Release with parallel compilation.
SRC="$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))"
[ -f "$1/CMakeCache.txt" ] && [ "$1/CMakeCache.txt" -nt "$SRC/CMakeLists.txt" ] || cmake -S "$SRC" -B "$1" -G "Visual Studio 17 2022" -A x64 >"$1.cfg.log" 2>&1 || { tail -20 "$1.cfg.log"; exit 1; }
# MSBuild's file tracker ignores headers in some folders (anything under AppData), which leaves stale
# objects behind after a header edit. Drop every object older than the newest header or shader.
NEWEST=$(find "$SRC/src" \( -name "*.h" -o -name "*.hlsl" \) -printf "%T@ %p\n" | sort -n | tail -1 | cut -d" " -f2-)
find "$1" -path "*.dir/Release/*.obj" ! -newer "$NEWEST" -delete
cmake --build "$1" --config Release --parallel 8 >"$1.build.log" 2>&1; rc=$?
grep -E "error|warning [CX]" "$1.build.log" | grep -vE "C4244|_Ty" | sed "s/\[C:.*vcxproj\]//; s/^.*\\\\src\\\\/src\\\\/" | cut -c1-260 | sort -u | head -30
[ $rc = 0 ] && echo "build ok"; exit $rc
