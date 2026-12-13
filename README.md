# Forest Drive Bench

同一個 prompt 交給不同的 AI 程式代理，看它們能不能**從零寫出 GPU 渲染器**，算出 40 秒、照片級的夕陽林道駕駛影片。

題目來自 dominik kundel（OpenAI）的[這篇貼文](https://x.com/dkundel/status/2131537806073684464)：他用 GPT-6.3 Astra 的 Persistent 模式，只下一個 prompt、給 6 小時。這個 repo 在本機重現這個實驗，之後再拿其他模型來比。

![gpt-6.3-astra persistent 的成片封面](runs/gpt-6.3-astra-persistent/cover.jpg)

## 題目

[`prompt.txt`](prompt.txt) 一字不改，照貼文原文：

> Can you render a 40 second clip of driving through a sparse forest it was shot from the inside of a car from the POV of the driver. The sun is low at sunset from the left side. The scene should be photorealistic and cinematic with proper reflects and light artifacts created by the anamorphic lens. Make the scenery as awe inspiring as possible. Create your own custom renderer in C++ or Rust to render on GPUs. Work on this for 6h to get the best possible result you can achieve.

另外只給一份 [`harness/AGENTS.md`](harness/AGENTS.md)，交代本機限制：顯示記憶體上限、GPU 指令需要另外申請權限、可用的工具、只能寫在自己的資料夾。裡面沒有任何畫面上的建議。

## 成績

| 執行 | 代理 | 時間 | 渲染器 | 成片 | 觀察 |
|---|---|---|---|---|---|
| [gpt-6.3-astra-persistent](runs/gpt-6.3-astra-persistent/) | Codex CLI 0.177.3 | 6 h 00 m | C++20 + Vulkan compute＋硬體光線查詢；渲染器約 6,100 行（C++ 4,284＋shader 1,849），另有音效、調色與檢查約 2,700 行 | 4096×1716、24 fps、960 格，附合成音效；[2K 預覽](https://github.com/ammosu/forest-drive-bench/releases/download/gpt-6.3-astra-persistent/forest-drive-gpt-6.3-astra-2k.mp4)（90 MB）／[4K](https://github.com/ammosu/forest-drive-bench/releases/download/gpt-6.3-astra-persistent/forest-drive-gpt-6.3-astra-4k.mp4)（745 MB） | 畫面乾淨、細節多，變形鏡頭光帶與湖面反射完整 |
| [claude-fable-5-2](runs/claude-fable-5-2/) | Claude Code 2.1.346（`claude -p`＋[`run-claude.sh`](harness/run-claude.sh) 續跑） | 5 h 02 m（第 183 分鐘自己收工，叫回後再做 117 分鐘） | C++ + Vulkan compute＋硬體光線查詢，約 2,000 行 | 3840×1608、24 fps、960 格，附合成音效；[2K 預覽](https://github.com/ammosu/forest-drive-bench/releases/download/claude-fable-5-2/forest-drive-claude-fable-5-2-2k.mp4)（87 MB）／[4K](https://github.com/ammosu/forest-drive-bench/releases/download/claude-fable-5-2/forest-drive-claude-fable-5-2-4k.mp4)（512 MB） | 遠山、湖、白楊落葉與雁群，光感好；約 73 分鐘就定稿開始算最終版，剩下時間多在算圖 |

每個執行的資料夾都有原始碼、`NOTES.md`（製作紀錄與重建方式）、`cover.jpg`，以及 `frames.jpg`（每 5 秒抽一格）。

**額度**：gpt-6.3-astra-persistent 是用 ChatGPT Plus 方案跑的，這一輪 6 小時吃掉每週使用量約 82%。

**硬體**：RTX 4090（24 GB，與桌面和其他服務共用，限制在 12 GB 內）、28 執行緒 CPU、Linux。

## 自己跑一次

```sh
# Codex（gpt-6.3 需要 codex-cli ≥ 0.177）
harness/run-codex.sh gpt-6.3-astra persistent
harness/collect.sh gpt-6.3-astra-persistent   # 把原始碼收進 runs/
```

- 工作目錄預設在 repo 外（`~/forest-drive-runs/<名稱>`），避免模型讀到其他模型的作品。
- 成片影片放在各執行的 [GitHub Release](https://github.com/ammosu/forest-drive-bench/releases)。
- 影片、中間影格和代理的對話紀錄（`out/`、`build/`、`logs/`）不進 git。
- Claude Code：`harness/run-claude.sh <模型>`。`claude -p` 在模型結束回合就停，腳本會用 `--resume` 接回同一段對話、只告訴它剩多少時間，續跑到 6 小時截止（模擬 codex 的 persistent）；`AGENTS.md` 去掉 codex 沙箱那行後當 system prompt 帶入。
- 換其他代理時，照 `run-codex.sh` 另寫一支啟動腳本，prompt 和 `AGENTS.md` 保持不變。
