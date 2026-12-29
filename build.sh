#!/bin/bash
# Builds the PS5 title into dist/PPSA99821 from the lifted C in generated/ (tools/lift.sh).
# The PS5 toolchain, RADV, DXVK and SDL3 are the ones the DiRT 3 port already built,
# in a Docker volume: build DiRT 3's title there first (BUILD_VOLUME=<name> to change it).
#   ./build.sh            compile, link, sign
#   ./build.sh package    also copy your Steam folder (GAME_DIR) into dist/PPSA99821
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
VOLUME=${BUILD_VOLUME:-gt4ps5-build-data} IMAGE=dirt3ps5-build NAME=nightsps5
ID=PPSA99821
die() { echo "error: $*" >&2; exit 1; }
docker info > /dev/null 2>&1 || die "Docker is not running."
docker image inspect "$IMAGE" > /dev/null 2>&1 || die "no $IMAGE image: build the DiRT 3 port first"
[ -f "$HERE/generated/lift/sources.txt" ] || die "no lifted code: run tools/lift.sh"
docker rm -f "$NAME" > /dev/null 2>&1 || true
mkdir -p "$HERE/dist"
docker run -d --name "$NAME" -v "$VOLUME":/build -v "$HERE":/work "$IMAGE" sleep infinity > /dev/null
trap 'docker rm -f "$NAME" > /dev/null 2>&1 || true' EXIT
docker exec "$NAME" bash /work/tools/container/title.sh
if [ "${1:-}" = package ]; then
    GAME=${GAME_DIR:-$HERE/../../pc-source/Steam/NiGHTS Into Dreams}
    [ -f "$GAME/Nights.exe" ] || die "no $GAME/Nights.exe (set GAME_DIR to the Steam folder)"
    rsync -a "$GAME" "$HERE/dist/$ID/"
    echo "game folder copied"
fi
echo "Done: $HERE/dist/$ID  ->  copy to /data/homebrew/$ID on the console"
