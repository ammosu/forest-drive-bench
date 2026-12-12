#!/usr/bin/env python3
import argparse
import numpy as np
from pathlib import Path
import subprocess
p=argparse.ArgumentParser()
p.add_argument('video')
p.add_argument('--output',default='out/temp/metrics.csv')
p.add_argument('--frames',type=int,default=960)
p.add_argument('--quiet',action='store_true')
a=p.parse_args()
w,h=480,202
ff=subprocess.Popen(['ffmpeg','-nostdin','-loglevel','error','-threads','6','-i',a.video,'-an','-vf',f'scale={w}:{h}:flags=area,format=gray','-f','rawvideo','pipe:1'],stdout=subprocess.PIPE)
data=[]
prev=None
while raw:=ff.stdout.read(w*h):
    if len(raw)!=w*h: raise ValueError('partial frame')
    y=np.frombuffer(raw,dtype=np.uint8).reshape(h,w).astype(np.float32)
    delta=0 if prev is None else np.mean(abs(y-prev))
    main=y[h//6:4*h//5,w//5:4*w//5]
    road=y[13*h//20:8*h//10,9*w//20:13*w//20]
    cabin=y[-h//9:,w//4:4*w//5]
    data.append([len(data),np.mean(y),np.mean(y>245)*100,np.mean(y<6)*100,delta,np.mean(main),np.mean(road),np.mean(cabin)])
    prev=y
if ff.wait(): raise ValueError('decode error')
x=np.array(data)
np.savetxt(a.output,x,delimiter=',',fmt='%.5f',header='frame,Y,high,low,diff,main,road,cabin',comments='')
d=np.diff(x[:,1])
print(len(x),'frames. 0/5/50/95/100 percentiles')
for j,s in enumerate('Y highlights shadows meanDelta center road cabin'.split()):
    print(f'{s:10s}',np.round(np.percentile(x[1:,j+1],[0,5,50,95,100]),2))
print('largest changes',[(int(i)+1,round(float(d[i]),1)) for i in np.argsort(-abs(d))[:12]])
print('mean per 2s',np.round([np.mean(y[:,1]) for y in np.array_split(x,20)],1))
if not a.quiet:
    print('darkest, brightest',x[x[:,1].argmin()],x[x[:,1].argmax()])
assert len(data)==a.frames
assert x[1:,4].min()>.1,'repeated frames'
