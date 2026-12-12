#!/usr/bin/env bash
# 把一次執行的原始碼收進 runs/<名稱>/（不含 out/ build/ logs/ 等大型或私人檔案）
set -euo pipefail
name=${1:?name}
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${FDB_WORK:-$HOME/forest-drive-runs}/$name
dest="$repo/runs/$name"; mkdir -p "$dest"
rsync -a --exclude .git --exclude out/ --exclude build/ --exclude logs/ \
  --exclude target/ --exclude __pycache__/ --exclude '*.mp4' --exclude '*.wav' \
  --exclude '*.rgb48' --max-size=5m "$work/" "$dest/"
echo "已收進 $dest；記得補 cover.jpg、frames.jpg 並更新 README 的成績表"
