#!/usr/bin/env python3
"""比較兩批線性處理後的 16 位元畫格，檢查差異是否局限在預期範圍。"""
from pathlib import Path
import numpy as np
import argparse
p=argparse.ArgumentParser()
p.add_argument('first',type=Path)
p.add_argument('second',type=Path)
p.add_argument('-W',type=int,default=3840)
p.add_argument('-H',type=int,default=1608)
p.add_argument('--n',type=int,default=10)
a=p.parse_args()
shape=(a.H,a.W,3)
def read(f):
    return np.fromfile(f,dtype='<u2').reshape(shape).astype(np.float32)/257
print('frame/global MAE/road MAE/road RMS/road Y bias/99% error/upper MAE')
for f in sorted(a.first.glob('f-*.rgb48'))[:a.n]:
    if not (a.second/f.name).exists():continue
    diff=read(f)-read(a.second/f.name)
    s=diff[int(.54*a.H):int(.8*a.H),int(.25*a.W):int(.62*a.W)]
    values=[np.mean(abs(diff)),np.mean(abs(s)),np.sqrt(np.mean(s*s)),np.mean(s),np.percentile(abs(s),99),np.mean(abs(diff[:int(.46*a.H)]))]
    print(f.name,' '.join(f'{v:9.4f}' for v in values))
