#!/usr/bin/env python3
"""用完整一趟的線性測光決定緩慢的曝光變化。每次單獨渲染某格也能重現。"""
from pathlib import Path
import argparse
import numpy as np

parser = argparse.ArgumentParser()
parser.add_argument('stats',type=Path)
parser.add_argument('--write',type=Path)
parser.add_argument('--frames',type=Path)
args=parser.parse_args()
data=np.genfromtxt(args.stats,names=True,delimiter=',',dtype=np.float64)
N=len(data)
assert N==960 and np.all(data['frame']==np.arange(N)), '需要 24 fps 的完整測光檔'
t=np.arange(N)/24
def gaussian(x, radius):
    margin=int(np.ceil(radius*3.5*24))
    kernel=np.exp(-.5*(np.arange(-margin,margin+1)/(24*radius))**2)
    raw=np.pad(x,margin,mode='edge')
    return np.convolve(raw,kernel/kernel.sum(),'valid')
vis=data['visible']
ev=data['EV']
high=data['high']
low=data['low']
# 僅補償一部分光差，讓穿過林蔭與走出林外仍有層次。
score=ev+.24*vis+1.31*high-.46*low
smooth=gaussian(score,.82)
stops=np.clip((np.mean(smooth)-smooth)*.352+.095,-.245,.533)
stops=gaussian(stops,.438)
ticks=np.arange(81)*.5
values=np.interp(ticks,t,stops)
measures=[ev,vis,high,low,stops,data['frameTime']]
names=['exterior','sun','high','low','adjust EV','seconds']
if args.frames:
    y=np.genfromtxt(args.frames,names=True,delimiter=',',dtype=np.float64)
    measures.append(y['Y'])
    names.append('Y')
    d=np.diff(y['Y'])
    pos=np.argsort(-np.abs(d))[:12]+1
    print('最大相鄰亮度變動')
    for i in pos:
        print(f"{i:4d}  ΔY {d[i-1]:6.2f}  日輪 {vis[i-1]:.2f}→{vis[i]:.2f}  ΔEV {ev[i]-ev[i-1]:5.2f}")
for x,label in zip(measures,names):
    print(f'{label:>10s}',np.round(np.percentile(x,[0,5,25,50,75,95,100]),4))
print('  sec',' '.join(f'{name:>9s}' for name in names))
for i in range(0,N,48):
    print(f'{t[i]:5.0f}',' '.join(f'{np.mean(x[i:i+48]):9.3f}' for x in measures))
print(f"最長 GPU 等待 {np.max(data['gpuWaitMs']):.2f} ms，峰值 {np.max(data['allocatedMiB'])/1024:.2f} GiB")
if args.write:
    with args.write.open('w') as f:
        f.write('// tools/photometry.py 產生。相隔半秒，以曝光級數為單位。\n')
        for i in range(0,len(values),6):
            f.write('    '+', '.join(f'{v:+.5f}f' for v in values[i:i+6])+',\n')
