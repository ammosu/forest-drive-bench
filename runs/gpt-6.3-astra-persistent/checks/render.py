#!/usr/bin/env python3
"""逐格比對原始檔、統計、輸出時間軸和資源用量。"""
from pathlib import Path
from datetime import datetime, timedelta
import argparse
import numpy as np

def quantiles(values):
    return ' '.join(f'{x:.2f}' for x in np.percentile(values, [0, 5, 50, 95, 100]))

def check(csv, partial=False, count=960):
    config=Path(str(csv)+'.config').read_text().split()
    prefix=config[0]
    width,height=map(int, config[1:3])
    samples,first,step=map(int, config[5:8])
    fps=float(config[8])
    a=np.atleast_1d(np.genfromtxt(csv,delimiter=',',names=True,dtype='f8'))
    if not len(a):
        print('等待第一格')
        return
    assert np.isfinite(a.view('f8')).all()
    assert np.all(a['frame']==first+np.arange(len(a))*step)
    assert np.all(abs(a['seconds']-a['frame']/fps)<.0001)
    assert np.all((a['passes']>0)&(a['passes']<=samples))
    assert np.all((a['meanSamples']>0)&(a['meanSamples']<=a['passes']+.001))
    assert np.all((a['visible']>=0)&(a['visible']<=1))
    assert np.all((a['fullFraction']>=0)&(a['fullFraction']<=1))
    assert a['allocatedMiB'].max()<12*1024 and a['maxRSSKiB'].max()<16*1024**2
    assert a['gpuWaitMs'].max()<1000
    frames=len(a)
    # 上一格寫完後才會記錄下一格，最後一格可能正在寫入。
    for i in a['frame'][:frames-int(partial)]:
        f=Path(f'{prefix}{int(i):05d}.rgb48')
        if not f.exists() or f.stat().st_size!=width*height*6:
            raise ValueError(f'輸出不完整 {f}')
    print(f'{width}×{height}, {fps:g} fps, {frames}/{count} frames, {frames/fps:.3f} s')
    print(f"GPU {max(a['allocatedMiB'])/1024:.3f} GiB, CPU {max(a['maxRSSKiB'])/1024**2:.3f} GiB, max wait {max(a['gpuWaitMs']):.2f} ms")
    for k in ['frameTime','passes','meanSamples','visible','EV']:
        print(k,'average',round(float(a[k].mean()),3),'p0 5 50 95 100',quantiles(a[k]))
    print("primary samples", f"{a['meanSamples'].sum()*width*height:.4g}")
    if partial:
        recent=a['frameTime'][-60:].mean()
        print('latest 60',round(float(recent),3),'s, extrapolated completion',
              (datetime.now()+timedelta(seconds=(count-frames)*recent)).isoformat(timespec='seconds'))
    else:
        assert len(a)==count
    return a

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('csv',type=Path)
    parser.add_argument('--partial',action='store_true')
    parser.add_argument('-n',type=int,default=960)
    a=parser.parse_args()
    check(a.csv,a.partial,a.n)
