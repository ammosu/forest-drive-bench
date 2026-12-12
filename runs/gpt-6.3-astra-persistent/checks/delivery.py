#!/usr/bin/env python3
"""驗收 MP4 的軌道、逐格時間戳記、音軌同步、音量和色彩標記。"""
from fractions import Fraction
import argparse
import json
from pathlib import Path
import subprocess
import sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'sound'))
from dsp import rms,SR
from mix import meter

def require(condition, explanation):
    if not condition:
        raise ValueError(explanation)

def atoms(video):
    length=video.stat().st_size
    result=[]
    with video.open('rb') as f:
        while f.tell()<length:
            offset=f.tell()
            n=int.from_bytes(f.read(4),'big')
            tag=f.read(4)
            if n==1:n=int.from_bytes(f.read(8),'big')
            if n==0:n=length-offset
            require(8<=n<=length-offset,f'檔案區塊不完整 {tag} at {offset}')
            result.append(tag.decode('ascii'))
            f.seek(offset+n)
    require(result.index('moov')<result.index('mdat'),'影片沒有快速開始資訊')
    return result

def probe(path):
    exe=['ffprobe','-v','error','-show_streams','-show_format','-show_packets',
         '-show_entries','packet=stream_index,pts,dts,duration,size,flags','-of','json',str(path)]
    result=json.loads(subprocess.check_output(exe))
    streams=result['streams']
    require(len(streams)==2,'必須剛好有一條影像和一條聲音')
    v,a=streams
    require(v['codec_type']=='video' and a['codec_type']=='audio','軌道順序錯誤')
    return v,a,result['packets'],result['format']

def audio(path,first=0,n=None):
    exe=['ffmpeg','-nostdin','-hide_banner','-loglevel','error','-xerror','-err_detect','explode',
         '-i',str(path),'-map','0:a:0','-vn','-acodec','pcm_f32le','-f','f32le','pipe:1']
    c=np.frombuffer(subprocess.check_output(exe),dtype='<f4').reshape(-1,2)
    require(np.all(np.isfinite(c)) and abs(c).max()<.997,'聲音溢位')
    if n is not None:
        require(len(c)>=first+n,'原始音訊不夠長')
        c=c[first:first+n]
    return c

def timing(stream,packets,step,n):
    p=[q for q in packets if q['stream_index']==stream['index']]
    time=Fraction(stream['time_base'])
    require(stream['start_pts']==0,'播放起點有偏移')
    require(stream['duration_ts']*time==n*step,'軌道長度不符')
    require(all(int(z['size'])>0 and 'C' not in z['flags'] for z in p),'封包空白或損壞')
    require(int(stream['nb_frames'])==len(p),'軌道封包數不符')
    if stream['codec_type']=='video':
        require(len(p)==n,'影格數不符')
        require('K' in p[0]['flags'],'第一格非關鍵影格')
        require(all(q['pts']*time==i*step for i,q in enumerate(sorted(p,key=lambda z:z['pts']))),'顯示時間不連續')
        require(all(q['duration']*time==step for q in p),'影格長度不一致')
    else:
        # AAC 允許編碼器前導取樣，影片編輯清單已跳過。
        require(p[0]['pts']<=0 and p[-1]['pts']+p[-1]['duration']==n,'聲音的首尾時間有誤')
    require(all(q['dts']+q['duration']==r['dts'] for q,r in zip(p,p[1:])),'解碼時間不連續')

def check_video(args):
    v,a,p,info=probe(args.video)
    fmt=v['pix_fmt']
    n=args.frames
    fps=Fraction(args.fps)
    duration=n/fps
    ns=duration*SR
    require(duration>0 and ns.denominator==1,'音訊樣本數不是整數')
    ns=int(ns)
    require(abs(float(info['duration'])-float(duration))<=1.e-6,'容器長度不符')
    require((v['width'],v['height'])==(args.width,args.height),'畫面尺寸不符')
    require(v['sample_aspect_ratio']=='1:1','像素長寬比不符')
    require(Fraction(v['avg_frame_rate'])==fps==Fraction(v['r_frame_rate']),'幀率不符')
    require(v['field_order']=='progressive','影像不是逐行掃描')
    require(all(v[k]=='bt709' for k in ['color_space','color_transfer','color_primaries']),'BT.709 標記不完整')
    require(v['color_range']=='tv','播放訊號範圍錯誤')
    signature=(v['codec_name'],v['codec_tag_string'],v['profile'],fmt)
    require(signature in [('h264','avc1','High','yuv420p'),('hevc','hvc1','Main 10','yuv420p10le')],'影像編碼不符')
    if args.codec:require(args.codec==v['codec_name'],'指定的編碼不符')
    require((a['codec_name'],a['profile'],a['channels'],int(a['sample_rate']))==('aac','LC',2,SR),'音軌格式不符')
    timing(v,p,1/fps,n)
    timing(a,p,Fraction(1,SR),ns)
    print('MP4',' '.join(atoms(args.video)),f"{int(info['size'])/1.e6:.2f} MB")
    print(*signature, f"{v['width']}×{v['height']}, {fps} fps, {n} frames, {float(duration):.6f} s, {int(v['bit_rate'])*1.e-6:.2f} Mbps")
    print('AAC LC',SR,'Hz',ns,'samples',round(int(a['bit_rate'])*1.e-3,1),'kbps')
    x=audio(args.video)
    # 非整個 AAC 區塊的試片可有尾端填補。正式 40 秒恰為完整區塊。
    require(ns<=len(x)<=((ns+1023)//1024)*1024,'解碼樣本數不符')
    x=x[:ns]
    require(np.max(np.abs(np.mean(x,axis=0,dtype='f8')))<.002,'音訊直流偏移')
    cc=np.corrcoef(x.T)[0,1]
    require(.28<cc<.999,'立體聲或單聲道相容性異常')
    if ns>SR*2:
        level,spread,peak=meter(x)
        print('I / LRA / true peak',level,'LUFS',spread,'LU',peak,'dBTP','corr',round(cc,3))
        require(-26.<level<-17. and peak< -2.7,'整合音量或峰值超出預期')
    if args.master:
        ref=audio(args.master,int(args.start*SR/fps),ns)
        snr=20*np.log10(rms(ref)/max(rms(x-ref),1.e-12))
        print('PCM agreement',round(float(snr),2),'dB, channel RMS dBFS',np.round(10*np.log10(np.mean(x*x,axis=0,dtype='f8')),2))
        require(snr>17.,'音軌與母帶不一致，檢查起始偏移')
    if n==fps*40:
        # 第一個和最後一個聲音片段都有漸入或漸出，不得有硬切與斷訊。
        require(max(rms(x[:240]),rms(x[-240:]))<.007,'音檔首尾突變')
        w=x[SR//2:-SR//2].reshape(-1,SR//10,2)
        require(np.min(np.mean(w*w,axis=1))>1.e-5,'音檔中斷')
    print('OK')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('video',type=Path)
    parser.add_argument('--master',type=Path)
    parser.add_argument('--codec',choices=('h264','hevc'))
    parser.add_argument('-W','--width',type=int,default=4096)
    parser.add_argument('-H','--height',type=int,default=1716)
    parser.add_argument('-f','--start',type=int,default=0)
    parser.add_argument('-n','--frames',type=int,default=960)
    parser.add_argument('--fps',type=int,default=24)
    check_video(parser.parse_args())
