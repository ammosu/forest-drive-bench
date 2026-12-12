# 松林暮光 ｜ Forest Drive

40 秒的單一連續駕駛視角。以自製的 Larch 渲染器在 RTX 4090 離屏算圖。全片 960 格，原生 4096 × 1716、24 fps、172.8° 快門、BT.709 SDR。車內聲由相同行車路線合成，48 kHz 立體聲，無音樂與旁白。

## 2026-12-12 製作紀錄（台灣時間）

- 12:44 開始。用 C++20 生成約 467 公尺的路線、左駕車艙、疏林、湖島與雪峰。以 Vulkan 運算著色器和硬體光線查詢計算視線、遮蔽、間接光及反射。
- 13:29 首次全程試映。接著迭代路面微表面、水波、霧與雲層、玻璃重影、隨太陽遮蔽變化的橫向光帶和鏡片鬼影。以 240 Hz 計算車身和視線，時速約 40～44 公里。
- 15:31 開始 4K 算圖。每格採 16 個快門時段，先取樣 64 次，再依每個 8 × 8 區域的變異調整光線數，上限 1,024 次。RGB 每色保留 16 位元到編碼前。
- 16:22 以 480 Hz 四輪接地資料合成胎噪、引擎、風及路旁反射。16:46 完成光點修整，前後格只協助判斷，顏色取自當格。調光與編碼分批進行。
- 18:10 完成 960 格原始算圖。18:33 補算前 229 格，每像素平均取樣從 116 次提高至 275 次。成片約 2.17 兆個攝影機樣本。GPU 配置峰值 5.94 GiB，最長單批等待 48.32 毫秒。
- 18:34 核對取樣表、調光和反光修整。逐格量測日輪重心，距畫面左緣約 13.5%～39.1%，橫向光帶隨樹影遮蔽而減弱。
- 18:35 完成 H.264 與 2K 預覽。18:40 完成 10 位元版。三版都精確為 40 秒，無重複格，音訊封包相同。兩支 4K 影片逐格對照調光後的 RGB48，亮度 PSNR 分別為 46.22 和 48.39 dB。
- 18:41 完成兩版 4K 的封裝驗證。各版合併前後的 960 個影像封包與 960 張解碼畫面，逐一比對 SHA-256 都相同。

## 影片

- `out/final.mp4` 為 4K H.264，相容性較廣。
- `out/final-10bit.mp4` 為 4K HEVC Main 10，保留更多暗部與薄霧的色階。
- `out/preview.mp4` 為 2048 × 858 的完整預覽。三版共用同一段 48 kHz 立體聲。
- `out/drive.wav` 是未壓縮的 24 位元立體聲混音。`out/cover.jpg` 是封面。
- `out/progress/` 保留帶日期的試片、劇照和製作紀錄。封面取自第 38.25 秒。
- `out/progress/20261212-1841-final-rgb16-*.png` 保存第 12、344、918 格的原始調光結果。從第 0 格起算，每色 16 位元，已確認可無損還原。
- `out/larch-source.tar.gz` 含程式、著色器、取樣表和這份說明。在專案根目錄用 `(cd out && sha256sum -c SHA256SUMS)` 可核對交付檔案。

## 在新目錄重建

在原始碼根目錄執行。需要 Linux、g++ 支援 C++20 與 OpenMP、GNU Make、Vulkan 1.3 開發檔與具備硬體光線查詢的驅動、glslc、libpng、Python 3、NumPy、FFmpeg 和 ffprobe。FFmpeg 需含 zscale、libx264、libx265 與 AAC。原始、調光、修整後的 RGB48 序列各約 40.5 GB，建議預留 135 GB。

```sh
mkdir -p build out/temp
export TMPDIR="$PWD/build"
make -j4 all check
make -f tools/print.mk -j3 build/print build/repair build/compression build/transients
make -f sound/field.mk field
OPENBLAS_NUM_THREADS=1 python3 sound/mix.py

build/larch -w 4096 -h 1716 -q 2 -s 1024 --adaptive 1.055 --filter .86 \
  --pilot 64 --aperture .84 --tile 384 -f 0 -n 960 --raw --resume \
  --caps checks/samples.csv --stats out/temp/rebuild.csv -o out/temp/rebuild/f-
python3 checks/render.py out/temp/rebuild.csv

build/print 4096 1716 valley out/temp/print out/temp/rebuild/f-*.rgb48
build/repair out/temp/print out/temp/reel 4096 1716 0 960 960 > out/temp/repair.csv
python3 tools/master.py
python3 tools/master.py --ten
python3 tools/encode.py out/temp/reel out/preview.mp4 -W 4096 -H 1716 \
  --size 2048x858 --crf 17 --threads 6 --preset slow --audio out/temp/audio/drive.wav
python3 checks/frames.py out/final.mp4 --quiet
```

只有 `build/larch` 需要 GPU。想先看一格，可將算圖指令中的 `-f 0 -n 960` 改成 `-f 344 -n 1`，改用另一組 `--stats` 和 `-o` 路徑。`bash tools/still.sh 4096x1716 路徑/f-00344.rgb48 out/test.png` 可轉出調光前的單張圖。

`checks/samples.csv` 保存成片各格實際使用的取樣上限，重建時不需限時。中斷後可重跑同一條算圖指令續算。更換程式、著色器或參數時請選用新的統計表與輸出目錄。不同 GPU、驅動與編碼器版本可能產生些微差異。
