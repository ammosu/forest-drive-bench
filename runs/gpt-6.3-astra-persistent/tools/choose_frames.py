#!/usr/bin/env python3
"""從完整序列和相同版本的補算影格擇優。只建立硬連結，保留每個原檔。"""
import argparse
from collections import Counter
import math
import os
from pathlib import Path
import subprocess

HEADER = 'frame,seconds,sunX,sunY,visible,EV,high,low,frameTime,maxRSSKiB,allocatedMiB,gpuWaitMs,meanSamples,fullFraction,passes'

def signature(path):
    return Path(str(path)+'.config').read_text().split()

def atomic(path, text):
    tmp = path.with_suffix(path.suffix+'.partial')
    tmp.write_text(text)
    tmp.replace(path)

def choose(inputs, folder, count, grade=None, live=False):
    common = signature(inputs[0])
    if len(common)!=16 or common[6:8]!=['0','1'] or common[4]!='0':
        raise ValueError('第一批須由第 0 格開始，連續渲染正式鏡頭')
    if any(ch.isspace() for ch in str(folder)):
        raise ValueError('輸出路徑不可含空格')
    width,height = map(int,common[1:3])
    size = width*height*6
    best = {}
    for job,src in enumerate(inputs):
        config = signature(src)
        if config[1:6]!=common[1:6] or config[8:16]!=common[8:16]:
            raise ValueError(f'程式指紋或取樣設定不同 {src}')
        if (folder/'f-').resolve()==Path(config[0]).resolve() or folder.with_suffix('.csv').resolve()==src.resolve():
            raise ValueError('選格輸出須使用獨立路徑')
        first,step = map(int,config[6:8])
        picks = list(map(int,config[16:]))
        head,*lines = src.read_text().splitlines()
        if head!=HEADER:
            raise ValueError(f'欄位不符 {src}')
        seen = set()
        for pos,line in enumerate(lines):
            if live and pos==len(lines)-1 and line.count(',')!=14:
                break
            fields = line.split(',')
            k,cap = int(fields[0]),int(fields[-1])
            if len(fields)!=15 or not all(math.isfinite(float(v)) for v in fields):
                raise ValueError(f'數據異常 {src} 第 {k} 格')
            expected = picks[pos] if picks else first+pos*step
            if k!=expected or k in seen or not 0<=k<count or abs(float(fields[1])-k/float(config[8]))>=.0001:
                raise ValueError(f'時間軸異常 {src} 第 {k} 格')
            seen.add(k)
            if cap<64 or cap>int(common[5]) or (cap%32 and cap!=int(common[5])) or not 0<float(fields[12])<=cap+.001:
                raise ValueError(f'取樣設定異常 {src} 第 {k} 格')
            image = Path(f'{config[0]}{k:05d}.rgb48')
            if not image.is_file() or image.stat().st_size!=size:
                if live and pos==len(lines)-1:
                    break
                raise ValueError(f'檔案不完整 {image}')
            # sunX/Y 是快門期間可見光量的重心，遮蔽時會隨光線數微移。
            # 鏡頭時間已在上面核對。這裡只排除超出日輪投影範圍的偏移。
            if k in best:
                old = best[k][2].split(',')
                if math.hypot(*(float(old[j])-float(fields[j]) for j in (2,3))) > .025*width:
                    raise ValueError(f'鏡頭位置不一致 {src} 第 {k} 格')
            if k not in best or cap>best[k][0]:
                best[k] = (cap,image,line,job)
    if not best or set(best)!=set(range(len(best))) or (not live and len(best)!=count):
        raise ValueError('影格不連續或尚未完成')
    folder.mkdir(parents=True,exist_ok=True)
    pending,rows = [],[HEADER]
    for k in range(len(best)):
        cap,image,line,job = best[k]
        frame = folder/f'f-{k:05d}.rgb48'
        changed = frame.exists() and not image.samefile(frame)
        if changed or not frame.exists():
            tmp = frame.with_suffix('.link')
            if tmp.exists():
                if not tmp.samefile(image):
                    raise ValueError(f'硬連結暫存與來源不同 {tmp}')
            else:
                os.link(image,tmp)
            tmp.replace(frame)
        rows.append(line)
        if grade:
            output = grade/frame.name
            if changed or not output.exists() or output.stat().st_size!=size or output.stat().st_mtime_ns<frame.stat().st_mtime_ns:
                pending.append(frame)
    if pending:
        subprocess.run(['build/print',str(width),str(height),'valley',grade,*pending],check=True)
    common[0] = str(folder/'f-')
    csv = folder.with_suffix('.csv')
    atomic(Path(str(csv)+'.config'),' '.join(common)+'\n')
    atomic(csv,'\n'.join(rows)+'\n')
    print(len(best),'格，各批採用格數',dict(Counter(inputs[v[3]].stem for v in best.values())))
    print('調光',len(pending),'格，記錄儲存於',csv)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('jobs',type=Path,nargs='+',help='第一個 CSV 為完整序列，接著列出補算批次')
    p.add_argument('--output',type=Path,default=Path('out/temp/selected'))
    p.add_argument('--grade',type=Path,help='指定調光目錄時，處理新增和更新的原始影格')
    p.add_argument('-n',type=int,default=960)
    p.add_argument('--live',action='store_true',help='算圖中略過尚未寫完的最後一格')
    a=p.parse_args()
    choose(a.jobs,a.output,a.n,a.grade,a.live)
