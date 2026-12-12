#!/usr/bin/env python3
"""跟隨日輪並檢查實際輸出。量測日輪位置、光帶與遮蔽量的關係。"""
from pathlib import Path
import argparse
import numpy as np

def spot(w,h,sx,sy):
    p,q=sx-w/2,sy-h/2
    focal=np.tan(np.deg2rad(46.5))
    x,y=p,q
    for _ in range(4):
        r=(x*x+y*y)*(2*focal/w)**2
        x=p/(.974+.018*r)
        y=q/(.974+.016*r)
    return x+w/2,y+h/2

def measure(path,w,h,sx,sy):
    raw=np.memmap(path,mode='r',dtype='<u2',shape=(h,w,3))
    ox,oy=spot(w,h,sx,sy)
    # 日輪右方的拉光，扣除同一橫向位置、離光帶上下各約一個百分點畫寬的底色。
    x=np.linspace(ox+.099*w,ox+.358*w,173)
    x=np.clip(np.floor(x),0,w-1).astype('i4')
    y=np.full_like(x,oy,dtype='f8')
    for _ in range(4):
        r=((x+.5-w/2)**2+(y-h/2)**2)*(2*np.tan(np.deg2rad(46.5))/w)**2
        dx=((x+.5-w/2)*(.974+.018*r)+w/2-sx)/w
        target=(sy-h/2)*(1.-dx*(.011-.024*dx))
        y=h/2+target/(.974+.016*r)
    def line(shift):
        v=np.clip(y+shift*w-.5,0,h-1.001)
        j=np.floor(v).astype('i4')
        r=(v-j)[:,None]
        return (raw[j,x]*(1-r)+raw[j+1,x]*r)/257.
    colors=line(-.00025)-.5*(line(.0091)+line(-.0091))
    c=np.median(colors[:,2]-.59*colors[:,0]-.41*colors[:,1])
    patch=max(2,int(w*.002))
    a,b=round(ox),round(oy)
    solar=raw[b-patch:b+patch,a-patch:a+patch]
    luma=np.mean(solar.reshape(-1,3),axis=0)@np.array([.2126,.7152,.0722])/257
    return ox/w,oy/h,c,luma

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('stats',type=Path)
    parser.add_argument('raw',type=Path)
    parser.add_argument('-W','--width',type=int,default=4096)
    parser.add_argument('-H','--height',type=int,default=1716)
    parser.add_argument('--csv',type=Path)
    args=parser.parse_args()
    rows=np.atleast_1d(np.genfromtxt(args.stats,names=True,delimiter=','))
    measured=[]
    for row in rows:
        k=int(row['frame'])
        path=args.raw/f'f-{k:05d}.rgb48'
        if not path.exists():continue
        x,y,blue,core=measure(path,args.width,args.height,row['sunX'],row['sunY'])
        measured.append([k,row['visible'],x,y,blue,core])
    data=np.array(measured)
    if args.csv:
        np.savetxt(args.csv,data,delimiter=',',fmt='%.7f',header='frame,visibility,x,y,streak,core',comments='')
    k,vis,x,y,blue,core=data.T
    print(len(x),'frames. Sun center (percent) min, median, max')
    for a in [x,y]:print(np.round(np.percentile(a*100,[0,50,100]),3))
    print('Fraction on left',round(np.mean(x<.5),5))
    print('Correlation of visibility with blue excess and luminance',
          np.round([np.corrcoef(vis,blue)[0,1],np.corrcoef(vis,core)[0,1]],4))
    print('visibility, frames, streak P5 / median / P95, solar Y median')
    for low,high in [(0,.005),(.005,.1),(.1,.33),(.33,.66),(.66,.92),(.92,1.01)]:
        sel=(vis>=low)&(vis<high)
        if not np.any(sel):continue
        print(low,high,sel.sum(),np.percentile(blue[sel],[5,50,95]).round(2),round(np.median(core[sel]),1))
    assert np.all(np.isfinite(data))
    assert np.all(x<.5)
    if np.count_nonzero(vis>.92)>20 and np.count_nonzero(vis<.005)>20:
        assert np.median(blue[vis>.92])>np.median(blue[vis<.005])+2
if __name__=='__main__':main()
