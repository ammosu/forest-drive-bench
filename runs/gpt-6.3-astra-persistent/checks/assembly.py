#!/usr/bin/env python3
"""確認 MP4 分批封裝後的影格在解碼時保持逐位元相同。"""
from pathlib import Path
import argparse
import subprocess

def decoded(movie):
    cmd=['ffmpeg','-loglevel','error','-nostdin','-xerror','-threads','6','-i',str(movie),
         '-map','0:v:0','-an','-fps_mode','passthrough','-c:v','rawvideo','-threads','3',
         '-f','framehash','-hash','sha256','pipe:1']
    result=subprocess.check_output(cmd).decode()
    return [s.split(',')[-1].strip() for s in result.splitlines() if s and s[0]!='#']

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('video',type=Path)
    parser.add_argument('folder',type=Path)
    args=parser.parse_args()
    original=[]
    for piece in sorted(args.folder.glob('part-?.mp4')):
        original.extend(decoded(piece))
    final=decoded(args.video)
    if not final or len(final)!=len(original):
        raise ValueError(f'影格數不同 {len(original)} → {len(final)}')
    mismatch=[i for i,(a,b) in enumerate(zip(original,final)) if a!=b]
    if mismatch:
        raise ValueError(f'影像有差異 {mismatch[:16]}')
    print(f'{args.video}  {len(final)} decoded frames, all SHA-256 values identical')
if __name__=='__main__':main()
