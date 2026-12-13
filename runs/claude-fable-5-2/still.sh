#!/bin/bash
# usage: still.sh <name> <dir> <frame> [post args...]  -> out/progress/<name>.png
cd "$(dirname "$0")"
name=$1; dir=$2; frame=$3; shift 3
f=$(printf "%s/f_%05d.hdr16" "$dir" "$frame")
read w h < <(od -An -i -N8 "$f")
build/post --dir "$dir" --frames "$frame" $((frame+1)) "$@" | ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s ${w}x${h} -i - -frames:v 1 "out/progress/$name.png"
echo "out/progress/$name.png"
