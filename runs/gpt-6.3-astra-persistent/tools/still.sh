#!/usr/bin/env bash
# 將一格 16 位元輸出轉成檢視用 PNG
set -eu
ffmpeg -v error -y -f rawvideo -pix_fmt rgb48le -s:v "$1" -i "$2" -vf "${4:-format=rgb24}" -frames:v 1 -update 1 "$3"
