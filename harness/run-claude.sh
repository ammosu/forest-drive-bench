#!/usr/bin/env bash
# 用 Claude Code 跑一次挑戰：harness/run-claude.sh <模型> [執行名稱]
# 例：harness/run-claude.sh claude-fable-5-2
#
# claude -p 在模型結束回合時就停，不像 codex 的 persistent 會一直做到時間用完。
# 這裡用外層迴圈補上：模型提早收工時，用 --resume 接回同一段對話，
# 只告訴它現在幾點、還剩多久，請它繼續，直到 6 小時截止。
# 續跑訊息只講時間，不給畫面上的建議，跟 AGENTS.md 一樣保持中立。
set -euo pipefail
model=${1:?model}; name=${2:-$model}
repo=$(cd "$(dirname "$0")/.." && pwd)
work=${FDB_WORK:-$HOME/forest-drive-runs}/$name
budget_min=${FDB_BUDGET_MIN:-360}
[ -e "$work" ] && { echo "已存在：$work" >&2; exit 1; }
mkdir -p "$work/logs"; cd "$work"; git init -q
cp "$repo/prompt.txt" .
# AGENTS.md 去掉 codex 沙箱那行（Claude 沒有沙箱，GPU 直接可用），存成 CLAUDE.md
grep -v 'The sandbox hides the GPU' "$repo/harness/AGENTS.md" > CLAUDE.md
date -Is > STARTED_AT
start=$(date +%s); deadline=$((start + budget_min*60))
sid=$(cat /proc/sys/kernel/random/uuid)
echo "$sid" > logs/session_id

# 隔離：不載入本機 MCP（Gmail、Slack…）與使用者設定；CLAUDE.md 改用 system prompt 帶入
common=(--model "$model"
  --strict-mcp-config --mcp-config '{"mcpServers":{}}' --setting-sources ""
  --append-system-prompt "$(cat CLAUDE.md)"
  --allowedTools "Bash Read Write Edit Glob Grep"
  --permission-mode acceptEdits --output-format stream-json --verbose)

log() { echo "$(date '+%F %T') $*" | tee -a logs/timing.txt; }
remaining() { echo $(( (deadline - $(date +%s)) / 60 )); }

log "start model=$model budget=${budget_min}m deadline=$(date -d @$deadline '+%F %T')"
timeout $(( budget_min + 15 ))m claude -p "$(cat prompt.txt)" --session-id "$sid" "${common[@]}" \
  >> logs/run.jsonl 2>> logs/run.err || log "first call exit $?"
log "turn 1 ended, $(remaining) min left"

turn=1; quick=0
while [ "$(remaining)" -gt 10 ]; do
  turn=$((turn+1)); t0=$(date +%s); left=$(remaining)
  msg="It is now $(date '+%H:%M'). The 6h budget is not used up: about $left minutes remain until the deadline ($(date -d @$deadline '+%H:%M')). Keep working on this to get the best possible result you can achieve, and make sure out/final.mp4 is your best version before the deadline."
  timeout $(( left + 15 ))m claude -p "$msg" --resume "$sid" "${common[@]}" \
    >> logs/run.jsonl 2>> logs/run.err || log "turn $turn exit $?"
  used=$(( ($(date +%s) - t0) / 60 ))
  log "turn $turn ended after ${used} min, $(remaining) min left"
  # 連續三次不到 3 分鐘就收工，代表模型不肯再做，停下來免得空轉燒錢
  if [ "$used" -lt 3 ]; then quick=$((quick+1)); else quick=0; fi
  [ "$quick" -ge 3 ] && { log "model keeps stopping immediately; giving up"; break; }
done
log "end, elapsed $(( ($(date +%s) - start) / 60 )) min, turns=$turn"
echo "完成：$work　收進 repo：harness/collect.sh $name"
