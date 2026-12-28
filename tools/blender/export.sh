#!/bin/sh
# export.sh <breed> <cache dir> <strands> <out.dog>: build the parts in parallel, then pack them.
BL="/c/Program Files/Blender Foundation/Blender 5.2/blender.exe"; HERE="$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)"
F="^PART|^PACKED|Error:|Traceback|File .*py"; export DOG_CACHE="$2"; mkdir -p "$2"
for part in body head jaw extras; do
  "$BL" --background --factory-startup --python "$HERE/export_dog.py" -- part $1 $part "$2/$1" $3 2>&1 | grep -E "$F" | head -14 &
done; wait
"$BL" --background --factory-startup --python "$HERE/export_dog.py" -- pack $1 "$2/$1" "$4" 2>&1 | grep -E "$F"
