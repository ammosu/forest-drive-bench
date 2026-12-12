#!/usr/bin/env python3
"""按聲音場資料渲染 48 kHz 立體聲。預設重算全部音軌，--reuse 僅供重混。"""
import argparse
from pathlib import Path
import re
import subprocess
import numpy as np
from dsp import Road,SR,KEEP,SECONDS,TIME,curve,rms,unit,shaped,stereo,decibel,write_pcm
from powertrain import motor
from rolling import road_sound,shell
from exterior import wind,echo_field
from cabin import damped,chamber

def meter(x):
    audio=np.ascontiguousarray(x,dtype='<f4')
    proc=subprocess.run(['ffmpeg','-hide_banner','-loglevel','info','-nostats',
        '-f','f32le','-ar',str(SR),'-ac','2','-i','pipe:0','-af',
        'ebur128=peak=true:framelog=verbose','-f','null','-'],
        input=audio.tobytes(),stderr=subprocess.PIPE,check=True)
    summary=proc.stderr.decode().split('Summary:')[-1]
    return [float(re.search(s+r':\s+([-+.0-9]+)',summary)[1]) for s in ('I','LRA','Peak')]

def sources(path):
    car=Road(path)
    def stem(key,x):
        print(f'{key:16s} RMS {rms(x[KEEP]):.3f} peak {abs(x[KEEP]).max():.3f}',flush=True)
        np.save(path/(key+'.npy'),x)
    engine,throttle=motor(car)
    stem('powertrain',engine)
    print('load',np.round(np.percentile(throttle[KEEP],[0,50,100]),3),flush=True)
    rolling,exterior=road_sound(car,True)
    stem('tyres',rolling)
    stem('suspension',shell(car))
    reflected,crowd=echo_field(car,exterior,True)
    stem('reflections',reflected)
    stem('wind',wind(car,crowd))

def combine(path,adjustment=0):
    # 依主要入射位置套用不同的車室反射，音量按車內路感混合。
    layers=[
        ('tyres',          0.,  (-.31,.53, .44),.211),
        ('powertrain',   -8.7,  ( .04,.65, .74),.191),
        ('suspension',   -6.1,  ( .03,.48,-.37),.177),
        ('wind',         -6.9,  (-.48,1.16,.51),.242),
        ('reflections', -15.7,  ( .02,1.2,-.46),.187)]
    y=0.
    for i,(key,db,origin,wet) in enumerate(layers):
        x=damped(np.load(path/(key+'.npy')),origin,1938+i,wet)
        if key=='powertrain':
            db+=adjustment
        y+=decibel(db)*x
    y=chamber(unit(y))
    # 消除低於可聆聽範圍的震動，略收輪腔的窄頻共鳴。
    y=shaped(y,[(3,-98),(13,-42),(19,-17),(24,-7),(31,-2.1),(39,-.65),
               (48,-.1),(60,-.36),(87,-.47),(122,.35),(157,-.07),(197,-1.4),
               (213,-1.96),(258,-.98),(383,-.56),(479,-.12),(593,.08),(750,.36),
               (1007,.79),(1350,1.05),(1910,1.13),(2750,.86),(3640,.87),
               (6420,1.),(9410,.47),(12310,-2.4),(16140,-8.3),(19600,-21.9),(23400,-67.)])
    # 低頻接近中置，側窗反射、鏡面風切和輪拱聲留在兩側。
    mid=y.mean(axis=1)
    side=.5*shaped(y[:,0]-y[:,1],[(9,-21),(38,-7.5),(74,-2.1),(145,.1),
              (380,.63),(590,1.04),(1320,.63),(3640,.28),(13100,0)],False)
    y=stereo(mid+side,mid-side)
    fade=np.sqrt(curve(TIME,0.,.174)*curve(SECONDS-TIME,0.,.348))
    return y[KEEP]*fade[KEEP,None].astype('f4')

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--path',type=Path,default=Path('out/temp/audio'))
    parser.add_argument('-o','--output',type=Path,default=Path('out/temp/audio/drive.wav'))
    parser.add_argument('--reuse',action='store_true')
    parser.add_argument('--motor',type=float,default=0.)
    parser.add_argument('--lufs',type=float,default=-21.5)
    args=parser.parse_args()
    if not args.reuse:
        sources(args.path)
    x=combine(args.path,args.motor)
    x*=np.float32(.0794/rms(x))
    value,span,peak=meter(x)
    change=min(args.lufs-value,-3.0-peak)
    x*=decibel(change)
    print('master RMS dB',np.round(20*np.log10(np.sqrt(np.mean(x**2,axis=0,dtype='f8'))),2))
    print('stereo correlation',np.round(np.corrcoef(x.T)[0,1],3))
    print('I LUFS / LRA LU / true peak dBTP',meter(x))
    args.output.parent.mkdir(parents=True,exist_ok=True)
    write_pcm(args.output,x)

if __name__=='__main__':
    main()
