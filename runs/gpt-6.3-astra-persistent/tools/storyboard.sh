#!/bin/bash
# 每秒取第一格，分兩張輸出以檢視連續鏡頭的構圖與光差。
set -euo pipefail
video=${1:?需指定影片}
prefix=${2:?需指定輸出前綴}
ffmpeg -v error -nostdin -threads 6 -i "$video" \
  -vf "select='not(mod(n,24))',scale=448:-2:flags=lanczos,tile=4x5:padding=2:margin=0" \
  -fps_mode passthrough -frames:v 2 -y "${prefix}-%d.png"
