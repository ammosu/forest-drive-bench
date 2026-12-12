"""以獨立高樣本參考評估重建影像。在高反差邊緣和低紋理區域分別統計。"""
from pathlib import Path
import argparse
import numpy as np
p=argparse.ArgumentParser()
p.add_argument("ref",type=Path)
p.add_argument("dirs",nargs="+",type=Path)
p.add_argument("-W",type=int,default=1280)
p.add_argument("-H",type=int,default=536)
a=p.parse_args()
def load(f):
    x=np.memmap(f,dtype='<u2',shape=(a.H,a.W,3),mode='r')
    return ((x[:,:,0]*.2126+x[:,:,1]*.7152+x[:,:,2]*.0722)/257.).astype('f4')
def slope(y):
    return np.hypot(*np.gradient(y))
scores={d:[] for d in a.dirs}
for f in sorted(a.ref.glob('f-*.rgb48')):
    y=load(f)
    g=slope(y)
    detail=(g>5)&(g<17)
    edge=g>17
    low=g<2.25
    for d in scores:
        if not (d/f.name).exists():continue
        x=load(d/f.name)
        err=x-y
        e2=err*err
        change=slope(x)
        scores[d].append([np.sqrt(e2[region].mean()) for region in (low,detail,edge)]+[
            change[detail].mean()/g[detail].mean(),change[edge].mean()/g[edge].mean(),
            err.mean(), np.percentile(abs(err),99.9)])
print('RMS flat, mid and edge. Gradient ratios mid and edge. Mean bias and P99.9 error.')
for d,values in scores.items():
    assert values
    print(d,len(values),np.round(np.mean(values,axis=0),5))
