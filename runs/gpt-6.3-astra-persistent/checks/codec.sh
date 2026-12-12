#!/usr/bin/env bash
# 標準輸出為逐格 CSV，末行 frame=-1 涵蓋整段影片
set -euo pipefail
video=${1:?需指定影片}
directory=${2:-out/temp/reel}
start=${3:-0}
frames=${4:-}
IFS=, read -r width height fmt count < <(ffprobe -v error -select_streams v:0 -show_entries stream=width,height,pix_fmt,nb_frames -of csv=p=0 "$video")
case "$fmt" in
  yuv420p10le) depth=10 ;;
  yuv420p) depth=8 ;;
  *) echo "無法比較 $fmt" >&2;exit 1;;
esac
ffmpeg -v error -nostdin -threads 4 -i "$video" -map 0:v:0 -an -frames:v "${frames:-$count}" -pix_fmt "$fmt" -c:v rawvideo -threads 2 -f rawvideo pipe:1 |
    build/compression "$directory/f-" "$width" "$height" "$start" "${frames:-$count}" "$depth"
