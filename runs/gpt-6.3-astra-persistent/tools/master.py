#!/usr/bin/env python3
"""將長鏡頭分四批編碼。每批由完整關鍵影格開始，僅在最後一次加入連續音訊。"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parent
COUNT=4
FPS=24
WIDTH,HEIGHT=4096,1716

def fingerprint(path):
    h=hashlib.sha256()
    with path.open('rb') as handle:
        while buf:=handle.read(1024*1024):
            h.update(buf)
    return h.hexdigest()

def streams(path):
    cmd=['ffprobe','-v','error','-show_data_hash','sha256','-show_entries',
         'stream=width,height,codec_name,profile,pix_fmt,level,time_base,nb_frames,duration_ts,extradata_hash',
         '-of','json',str(path)]
    return json.loads(subprocess.check_output(cmd))['streams']

def video_hashes(path):
    cmd=['ffprobe','-v','error','-select_streams','v:0','-show_packets',
         '-show_data_hash','sha256','-show_entries','packet=data_hash,pts','-of','json',str(path)]
    data=json.loads(subprocess.check_output(cmd))['packets']
    return [q['data_hash'] for q in sorted(data,key=lambda p:p['pts'])]

def signature(folder,start,n):
    stamp=[]
    for i in range(start,start+n):
        file=folder/f'f-{i:05d}.rgb48'
        if file.stat().st_size!=WIDTH*HEIGHT*6:
            raise ValueError(f'影格大小不符 {file}')
        stamp.append((file.name,file.stat().st_mtime_ns))
    return stamp

def encode(args,path,part):
    start=(part-1)*args.length
    source=signature(args.input,start,args.length)
    cmd=[sys.executable,str(ROOT/'encode.py'),str(args.input),str(path),
         '-W',str(WIDTH),'-H',str(HEIGHT),'-f',str(start),'-n',str(args.length),
         '--threads',str(args.threads),'--preset','slow','--crf','10' if args.ten else '12']
    if args.ten:cmd.append('--ten')
    subprocess.run(cmd,check=True)
    if source!=signature(args.input,start,args.length):
        raise ValueError('編碼時來源影格有變更')
    data=dict(frames=source,hash=fingerprint(path),part=part)
    path.with_suffix('.json').write_text(json.dumps(data,indent=1))

def join(args,pieces,output):
    metadata=[]
    for part,path in enumerate(pieces,1):
        receipt=json.loads(path.with_suffix('.json').read_text())
        source=signature(args.input,(part-1)*args.length,args.length)
        if receipt['hash']!=fingerprint(path) or receipt['part']!=part or receipt['frames']!=[list(k) for k in source]:
            raise ValueError(f'第 {part} 批影格或影片已更動，請重編該批')
        v,=streams(path)
        if v['time_base']!='1/24000' or v['duration_ts']!=1000*args.length or int(v['nb_frames'])!=args.length:
            raise ValueError(f'第 {part} 批時間軸不符')
        metadata.append(v)
    if not all(a==metadata[0] for a in metadata):
        raise ValueError('各批的解碼參數不同')
    if not args.audio.is_file():raise ValueError('找不到音軌')
    concat=pieces[0].parent/'parts.ffconcat'
    concat.write_text('ffconcat version 1.0\n'+''.join(f'file {p.name}\n' for p in pieces))
    stage=output.with_suffix('.partial.mp4')
    output.parent.mkdir(parents=True,exist_ok=True)
    cmd=['ffmpeg','-nostdin','-hide_banner','-loglevel','warning','-y',
         '-f','concat','-auto_convert','0','-i',str(concat),'-i',str(args.audio),
         '-map','0:v:0','-map','1:a:0','-c:v','copy','-tag:v','hvc1' if args.ten else 'avc1',
         '-c:a','aac','-b:a','288k','-ar','48000','-metadata:s:a:0','language=zxx',
         '-movie_timescale','48000','-video_track_timescale','24000',
         '-metadata','title=松林暮光 ｜ Forest Drive','-movflags','+faststart',
         '-t',f'{COUNT*args.length/FPS:.9f}',str(stage)]
    subprocess.run(cmd,check=True)
    verify=[sys.executable,str(ROOT.parent/'checks/delivery.py'),str(stage),
            '--master',str(args.audio),'--codec','hevc' if args.ten else 'h264','-n',str(COUNT*args.length)]
    subprocess.run(verify,check=True)
    expected=[item for part in pieces for item in video_hashes(part)]
    if expected!=video_hashes(stage):
        raise ValueError('合併前後影像資料不相同')
    print('逐格影像封包核對相同',len(expected))
    stage.replace(output)
    print(output,fingerprint(output))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--input',type=Path,default=Path('out/temp/reel'))
    parser.add_argument('--audio',type=Path,default=Path('out/temp/audio/drive.wav'))
    parser.add_argument('--ten',action='store_true')
    parser.add_argument('--threads',type=int,default=8)
    parser.add_argument('--length',type=int,default=240,help='單批格數，正式版為 240')
    group=parser.add_mutually_exclusive_group()
    group.add_argument('--part',type=int,choices=range(1,COUNT+1))
    group.add_argument('--join',action='store_true')
    args=parser.parse_args()
    if not 1<=args.length<=240:parser.error('不支援的長度')
    codec='hevc' if args.ten else 'avc'
    folder=Path(f'out/temp/master-{codec}-{args.length}')
    folder.mkdir(parents=True,exist_ok=True)
    pieces=[folder/f'part-{i+1}.mp4' for i in range(COUNT)]
    output=Path('out/final-10bit.mp4' if args.ten else 'out/final.mp4') if args.length==240 else folder/'proof.mp4'
    if not args.join:
        for part,piece in enumerate(pieces,1):
            if not args.part or args.part==part:encode(args,piece,part)
    if not args.part:join(args,pieces,output)
