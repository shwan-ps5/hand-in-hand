#!/usr/bin/env bash
# The launcher's pictures, drawn by the game itself: ps5/art/icon0.png, pic0.dds (with the name), pic1.dds.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p ps5/art
export SDL_VIDEODRIVER=offscreen
g++ -O2 -std=c++17 tools/dds.cpp -o build/dds
./build/hand --bare --screen icon --shot "${1:-7}" build/icon.ppm --size 3840 2160 --camera 0 "${2:-0.2}" 2.1 &
./build/hand --cover --screen ending --shot 13 build/pic0.ppm --size 3840 2160 &
./build/hand --bare --screen ending --shot 13 build/pic1.ppm --size 3840 2160 & wait
ffmpeg -loglevel error -y -i build/icon.ppm -vf "crop=1900:1900,scale=512:512:flags=lanczos" ps5/art/icon0.png
./build/dds build/pic0.ppm ps5/art/pic0.dds & ./build/dds build/pic1.ppm ps5/art/pic1.dds & wait
