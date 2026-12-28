#!/bin/sh
# package.sh <build dir>: gathers the finished app into dist/DesktopDog and a zip next to it.
set -e; SRC="$(cd "$(dirname "$0")/.." && pwd)"; OUT="$SRC/dist/DesktopDog"; mkdir -p "$OUT/assets"
cp "$1/Release/DesktopDog.exe" "$OUT/"; cp "$SRC"/assets/*.dog "$OUT/assets/"; cp "$SRC/docs/README.txt" "$SRC/tools/Install.ps1" "$SRC/tools/Uninstall.ps1" "$OUT/"
cp "$SRC/docs/PERFORMANCE.md" "$OUT/PERFORMANCE.txt"
cd "$SRC/dist" && python -c "import shutil; shutil.make_archive('DesktopDog', 'zip', '.', 'DesktopDog')" && du -sh DesktopDog DesktopDog.zip
