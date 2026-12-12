#!/usr/bin/env python3
"""用獨立取樣的高品質畫格檢查主觀亮度誤差與高光異常。"""
from pathlib import Path
import numpy as np
import argparse
p=argparse.ArgumentParser()
p.add_argument('reference',type=Path)
p.add_argument('alternates',type=Path,nargs='+')
p.add_argument('-W',type=int,default=1920)
p.add_argument('-H',type=int,default=804)
a=p.parse_args()
shape=(a.H,a.W,3)
def load(file):
    rgb=np.memmap(file,dtype='<u2',mode='r',shape=shape)
    return (rgb[:,:,0]*.2126+rgb[:,:,1]*.7152+rgb[:,:,2]*.0722).astype(np.float32)/257
def rms(s):
    return np.sqrt(np.mean(np.square(s)))
def compare(estimate,ref):
    e=estimate-ref
    road=e[int(.56*a.H):int(.76*a.H),int(.34*a.W):int(.58*a.W)]
    foliage=e[int(.08*a.H):int(.54*a.H),int(.37*a.W):int(.88*a.W)]
    mirror=e[int(.03*a.H):int(.18*a.H),int(.74*a.W):int(.931*a.W)]
    trim=e[int(.846*a.H):,int(.39*a.W):int(.66*a.W)]
    quant=np.percentile(abs(e),[95,99,99.9])
    return np.array([np.mean(e),rms(e),rms(road),rms(foliage),rms(mirror),rms(trim),*quant,np.mean(abs(e)>18)*1e6])
print('frame      group           bias    Y RMS  asphalt  foliage   mirror      car     95th     99th   99.9th  >18/MP')
summary={}
for r in sorted(a.reference.glob('f-*.rgb48')):
    ref=load(r)
    for folder in a.alternates:
        file=folder/r.name
        if file.exists():
            error=compare(load(file),ref)
            summary.setdefault(folder,[]).append(error)
            print(f'{r.stem:10s} {folder.name:10s}',' '.join(f'{v:8.3f}' for v in error))
for key,v in summary.items():
    print(f'{"MEAN":10s} {key.name:10s}',' '.join(f'{q:8.3f}' for q in np.mean(v,axis=0)))
