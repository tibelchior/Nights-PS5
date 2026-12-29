#!/bin/bash
# Packs the built title into dist/Nights-PS5-v<version>.zip: the title only, with none of the game's files.
#   tools/package-release.sh 1.0.0
# Run ./build.sh first. Needs Docker: licence texts are copied from the build volume (BUILD_VOLUME).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: tools/package-release.sh <version>}
ID=PPSA99821
SRC=$HERE/dist/$ID
[ -f "$SRC/eboot.bin" ] || { echo "error: no title: run ./build.sh first" >&2; exit 1; }
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
T=$STAGE/$ID
L=$T/licenses
mkdir -p "$L" "$T/data"
cp "$SRC/eboot.bin" "$T/"
cp -R "$SRC/sce_sys" "$SRC/sce_module" "$T/"
cp "$HERE/tools/CONTROLS.txt" "$T/"
cp "$HERE/LICENSING.md" "$HERE/NOTICE.md" "$L/"
cp "$HERE/LICENSE" "$L/GPL-3.0.txt"
cat > "$T/PUT_THE_GAME_FOLDER_HERE.txt" <<'TXT'
Copy your "NiGHTS Into Dreams" folder, as Steam installed it, into this folder, so that you have

  /data/homebrew/PPSA99821/NiGHTS Into Dreams/Nights.exe

Nothing in it needs changing.
TXT
docker run --rm -v "${BUILD_VOLUME:-gt4ps5-build-data}":/build:ro -v "$L":/out "${BUILD_IMAGE:-dirt3ps5-build}" sh -c 'set -e
    cp /build/game-dirt3/ps5-src/dxvk/LICENSE /out/DXVK-zlib.txt
    cp /build/PS5_Vulkan/.deps/work/radv-src/licenses/MIT /out/Mesa-MIT.txt
    cp /build/PS5_Vulkan/.deps/work/radv-src/docs/license.rst /out/Mesa-license.rst
    cp /build/PS5_PayloadSDK/LICENSE /out/PS5_PayloadSDK-GPL-3.0.txt
    f=$(find /build/game-dirt3 -maxdepth 4 -name LICENSE.txt -path "*SDL*" | head -1); [ -n "$f" ] && cp "$f" /out/SDL-zlib.txt'
find "$STAGE" -name .DS_Store -delete
# nothing of the game's data or from a run may ship
bad=$(cd "$T" && find . \( -iname '*.exe' -o -iname '*.dll' -o -iname '*.cfg' -o -iname '*.log' -o -iname 'NiGHTS*' \
    -o \( -iname '*.bin' ! -name eboot.bin \) -o -path './data/*' \))
[ -z "$bad" ] || { echo "error: files that must not ship:" >&2; echo "$bad" >&2; exit 1; }
OUT=$HERE/dist/Nights-PS5-v$VERSION.zip
rm -f "$OUT"
(cd "$STAGE" && zip -qr "$OUT" "$ID")
echo "wrote $OUT ($(du -h "$OUT" | cut -f1))"
unzip -l "$OUT" | tail -n +4
