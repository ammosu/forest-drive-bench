#!/bin/bash
# usage: final.sh <frames dir> <out.mp4> [crf] [extra post args]   -- grade all 960 frames, encode, mux the cabin ambience
set -e
cd "$(dirname "$0")"
dir=$1; out=$2; crf=${3:-16}
read w h < <(od -An -i -N8 "$dir/f_00000.hdr16")
[ -f out/audio.wav ] || build/audio out/audio.wav
build/post --dir "$dir" --frames 0 960 --fade 14 --total 960 "${@:4}" | \
  ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s ${w}x${h} -r 24 -i - -i out/audio.wav \
    -c:v libx264 -preset slow -crf $crf -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -movflags +faststart \
    -c:a aac -b:a 192k -shortest "$out"
ls -la "$out"
