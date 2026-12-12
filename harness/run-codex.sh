#!/usr/bin/env bash
# 用 Codex 跑一次挑戰：harness/run-codex.sh <模型> <推理強度> [執行名稱]
# 例：harness/run-codex.sh gpt-6.3-astra persistent
# 工作目錄放在 repo 外（預設 ~/forest-drive-runs/<名稱>），避免模型讀到其他模型的作品。
set -euo pipefail
model=${1:?model}; effort=${2:?effort}; name=${3:-$model-$effort}
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${FDB_WORK:-$HOME/forest-drive-runs}/$name
codex=${CODEX_BIN:-codex}   # gpt-6.3 需要 codex-cli ≥ 0.177
[ -e "$work" ] && { echo "已存在：$work" >&2; exit 1; }
mkdir -p "$work/logs"; cd "$work"; git init -q
cp "$repo/prompt.txt" "$repo/harness/AGENTS.md" .
date -Is > STARTED_AT
# --approve-for-me：沙箱照開；需要 GPU 的指令由自動審核放行後在沙箱外執行
systemd-run --user --collect --wait --unit="fdb-$name" -p MemoryMax=32G -p RuntimeMaxSec=8h \
  --setenv=PATH="$PATH" -- "$codex" exec --approve-for-me -m "$model" \
  -c model_reasoning_effort="$effort" -C "$work" --json -o "$work/logs/last.md" - \
  < prompt.txt > logs/run.jsonl 2> logs/run.err
echo "完成：$work　收進 repo：harness/collect.sh $name"
