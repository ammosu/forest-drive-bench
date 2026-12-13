#!/bin/bash
# usage: grid.sh <outname> <dir> f1 f2 f3 f4 [post args]
cd "$(dirname "$0")"; name=$1; dir=$2; fs=("$3" "$4" "$5" "$6"); shift 6
for f in "${fs[@]}"; do ./still.sh g$f $dir $f "$@" >/dev/null 2>&1; done
ffmpeg -loglevel error -y -i out/progress/g${fs[0]}.png -i out/progress/g${fs[1]}.png -i out/progress/g${fs[2]}.png -i out/progress/g${fs[3]}.png -filter_complex "[0][1]hstack[a];[2][3]hstack[b];[a][b]vstack,scale=1920:-1" out/progress/$name.png
