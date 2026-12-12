#!/usr/bin/env python3
"""把 Larch 輸出的 RGB48 逐格串到 FFmpeg，不必在 RAM 保留整段影片。"""
import argparse
from pathlib import Path
import subprocess, shutil, sys
p = argparse.ArgumentParser()
p.add_argument('folder',type=Path)
p.add_argument('output',type=Path)
p.add_argument('-W','--width',type=int,required=True)
p.add_argument('-H','--height',type=int,required=True)
p.add_argument('-n','--count',type=int,default=960)
p.add_argument('-f','--first',type=int,default=0)
p.add_argument('--fps',type=int,default=24)
p.add_argument('--prefix',default='f-')
p.add_argument('--audio',type=Path)
p.add_argument('--draft',action='store_true')
p.add_argument('--ten',action='store_true')
p.add_argument('--crf',type=float)
p.add_argument('--threads',type=int,default=8)
p.add_argument('--size',type=str)
p.add_argument('--preset',choices=('veryfast','fast','medium','slow','slower','veryslow'))
p.add_argument('--grain',action='store_true',help='測試保留顆粒的編碼參數')
a = p.parse_args()
if min(a.fps,a.width,a.height,a.count,a.threads)<=0 or a.first<0:
    p.error('時間軸、解析度或執行緒數不正確')
out_w,out_h=(map(int,a.size.split('x')) if a.size else (a.width,a.height))
if min(out_w,out_h)<16 or out_w%2 or out_h%2:
    p.error('YUV 4:2:0 需要偶數寬與高')
paths = [a.folder / f'{a.prefix}{i:05d}.rgb48' for i in range(a.first,a.first+a.count)]
for f in paths:
    if not f.is_file() or f.stat().st_size != a.width*a.height*6:
        sys.exit(f'遺失或尺寸錯誤 {f}')
if a.audio and not a.audio.is_file():
    sys.exit(f'沒有音軌 {a.audio}')
stage = a.output.with_suffix('.partial.mp4')
a.output.parent.mkdir(parents=True,exist_ok=True)
wh = a.size.replace('x',':') if a.size else 'iw:ih'
fmt = 'yuv420p10le' if a.ten else 'yuv420p'
args = ['ffmpeg','-hide_banner','-loglevel','warning','-y','-stats','-filter_threads','4',
        '-f','rawvideo','-pixel_format','rgb48le','-video_size',f'{a.width}x{a.height}',
        '-framerate',str(a.fps),'-i','pipe:0']
if a.audio:
    args += ['-ss',f'{a.first/a.fps:.9f}','-i',str(a.audio),'-map','0:v:0','-map','1:a:0','-c:a','aac','-b:a','288k','-ar','48000','-metadata:s:a:0','language=zxx']
else:
    args += ['-an']
# 全程保留 16 位元到亮色差矩陣轉換。畫面已有獨立的底片顆粒。
args += ['-vf',f'format=gbrp16le,zscale={wh}:matrixin=gbr:rangein=full:primariesin=bt709:transferin=bt709:range=limited:matrix=bt709:primaries=bt709:transfer=bt709:chromal=left:filter=spline36:dither=none,format={fmt},setsar=1,setparams=range=limited:color_primaries=bt709:color_trc=bt709:colorspace=bt709',
         '-pix_fmt',fmt,'-color_primaries','bt709','-colorspace','bt709','-color_trc','bt709','-color_range','tv',
         '-fps_mode','cfr','-threads',str(a.threads),'-g',str(2*a.fps)]
# 將 4K 版本的瞬間流量與解碼緩衝區限制在設定檔可容納的範圍。
if out_w>=3840:
    args+=['-maxrate','224M','-bufsize','224M']
if a.ten:
    level='level-idc=5.2:high-tier=1:' if out_w>=3840 else ''
    args+=['-c:v','libx265','-preset',a.preset or 'medium','-tag:v','hvc1','-crf',str(a.crf or 10),
           '-x265-params',f'{level}pools={a.threads}:frame-threads=3:aq-mode=3:aq-strength=0.8:colorprim=bt709:transfer=bt709:colormatrix=bt709:log-level=warning']
else:
    level='level=5.1:ref=5:' if out_w>=3840 else ''
    args+=['-c:v','libx264','-preset',a.preset or ('fast' if a.draft else 'slow'),'-profile:v','high','-crf',str(a.crf or (16 if a.draft else 13)),
           '-x264-params',f'{level}aq-mode=3:aq-strength=0.84:deblock=-1,-1:colorprim=bt709:transfer=bt709:colormatrix=bt709']
if a.grain:
    args += ['-tune','grain']
args += ['-movie_timescale','48000','-video_track_timescale',str(a.fps*1000),
         '-metadata','title=松林暮光 ｜ Forest Drive','-movflags','+faststart','-t',f'{a.count/a.fps:.9f}',str(stage)]
print(f'{len(paths)} frames, {a.width}×{a.height} → {a.output}',file=sys.stderr)
with subprocess.Popen(args,stdin=subprocess.PIPE) as ff:
    for path in paths:
        with path.open('rb') as file:
            shutil.copyfileobj(file,ff.stdin,length=1024*1024)
    ff.stdin.close()
    if ff.wait()!=0:
        sys.exit('FFmpeg 編碼錯誤')
stage.replace(a.output)
