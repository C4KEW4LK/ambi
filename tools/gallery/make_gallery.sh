#!/bin/sh
# Renders 5 seconds of every effect: a GIF, an MP4 and a WebM of each in Ambi/docs/effects/, with a sheet of
# stills of each with every setting changed in turn (make_variants.py) and README.md there listing them all;
# every effect in turn in Ambi/docs/effects.mp4 (and .webm); and a shorter preview of them all (the first
# 1.6 s of each) in Ambi/docs/effects.gif.
# Needs g++, ffmpeg (with libx264 and libvpx), python3 and Pillow (10.1 or later). Run from anywhere.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SK=$HERE/../../Ambi
OUT=$SK/docs/effects.gif
DIR=$SK/docs/effects
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
g++ -O2 -std=gnu++17 -I"$SK/src" "$HERE/gallery.cpp" "$SK"/src/effects/*.cpp -o "$WORK/gallery"
cd "$WORK"
./gallery 8 125 2 2>/dev/null   # 8 s to settle, then 125 frames (5 s), one every 2 steps (25 a second)
rm -rf "$DIR"
python3 "$HERE/make_variants.py" "$WORK/gallery" "$DIR" 16  # stills of every setting, after 16 s (all cores)
python3 "$HERE/make_gif.py" "$OUT" "$DIR" 2 80 128 20 2     # GIFs at 12.5 frames a second
python3 "$HERE/make_video.py" "${OUT%.gif}.mp4" "$DIR" 4 25  # videos at 25, 4 x size
ls -l "$OUT" "${OUT%.gif}.mp4" "${OUT%.gif}.webm"; du -sh "$DIR"
