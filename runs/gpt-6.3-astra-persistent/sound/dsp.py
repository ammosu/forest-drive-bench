"""離線合成用的取樣、濾波與空間化函式。訊號首尾各留一秒給濾波器。"""
from pathlib import Path
import wave
import numpy as np

SR=48000
RATE=480
SECONDS=40
N=SR*(SECONDS+2)
KEEP=slice(SR,SR*(SECONDS+1))
SAMPLE=np.arange(N,dtype=np.float64)
TIME=SAMPLE/SR-1.
LOGF=np.log2(np.maximum(np.fft.rfftfreq(N,1/SR),.01)).astype('f4')
K=np.arange((SECONDS+2)*RATE+1)/RATE-1.
F=np.float32
TAU=2*np.pi

def curve(x,lo,hi):
    t=np.clip((x-lo)/(hi-lo),0.,1.)
    return t*t*(3-2*t)

def rms(x):
    return np.sqrt(np.mean(np.square(x),dtype=np.float64))

def unit(x):
    return x*F(1/max(1e-12,rms(x[KEEP])))

def decibel(db):
    return F(10**(db/20))

def interp(x):
    return np.interp(TIME,K,x).astype('f4')

def smooth(x,seconds,fs=RATE):
    if seconds<=0:return x
    width=max(2,int(seconds*fs*3.6))
    k=np.exp(-.5*(np.arange(-width,width+1)/(fs*seconds))**2)
    return np.convolve(np.pad(x,(width,width),mode='edge'),k/k.sum(),mode='valid')

def wander(rng,seconds):
    x=smooth(rng.standard_normal(len(K)),seconds)
    return interp((x-x.mean())/(x.std()+1e-7))

def noise(rng):
    return rng.standard_normal(N,dtype='f4')

def shaped(x,points,normalize=True):
    # 振幅頻率響應以每倍頻的分貝控制。首尾的前後緩衝在母帶階段捨去。
    f,db=np.array(points,dtype=np.float64).T
    assert f.min()>0 and (np.diff(f)>0).all()
    filt=np.interp(LOGF,np.log2(f),db).astype('f4')
    response=np.exp(filt*F(np.log(10)/20))
    response[0]=0.
    X=np.fft.rfft(x,axis=0)
    X*=response if X.ndim==1 else response[:,None]
    y=np.fft.irfft(X,n=N,axis=0).astype('f4')
    return unit(y) if normalize else y

def colored(rng,points):
    return shaped(noise(rng),points)

def delay(x,seconds):
    # 分數取樣延遲。隨時間變動時也會改變到達頻率。
    return np.interp(SAMPLE-np.asarray(seconds,dtype='f8')*SR,SAMPLE,x).astype('f4')

def stereo(left,right):
    return np.stack([left,right],axis=1).astype('f4',copy=False)

def stereo_source(x,side,behind=False,spread=1.):
    # 頭部遮蔽以平滑的頻率響應和雙耳到達時間差近似。
    # side 的範圍為 -1 到 +1。低頻只保留小幅左右差。
    side=np.clip(side,-1.,1.)
    a=abs(side)*spread
    t=.00054*side
    muffled=shaped(x,[(10,0),(230,-.08),(690,-.64),(1700,-3.2),(4320,-7.2),(11400,-11),(20000,-10)],False)
    left=x+(muffled*.79-x)*(a*(side>0))
    right=x+(muffled*.79-x)*(a*(side<0))
    y=stereo(delay(left,.00031+.5*t),delay(right,.00031-.5*t))
    if behind:
        y=shaped(y,[(12,0),(420,-.26),(940,-1.8),(2700,-3.1),(5200,-1.8),(15000,-5.2)],False)
    return y

def write_pcm(path,x,seed=9046):
    # 呈交 FFmpeg 前先降到 24 位元 PCM。量化以獨立的三角分布抖動處理。
    if not np.isfinite(x).all() or np.max(abs(x))>=.99999:
        raise ValueError('PCM 訊號溢位')
    rng=np.random.default_rng(seed)
    y=np.rint(x.astype('f8')*8388607+rng.random(x.shape)-rng.random(x.shape)).astype('<i4')
    buf=y.view('u1').reshape(-1,4)[:,:3].copy()
    with wave.open(str(path),'wb') as f:
        f.setparams((2,3,SR,len(x),'NONE','PCM'))
        f.writeframes(buf.tobytes())

class Road:
    def __init__(self,path):
        self.path=Path(path)
        self.rows=np.genfromtxt(self.path/'road.csv',names=True,delimiter=',',dtype=np.float64)
        self.objects=np.genfromtxt(self.path/'reflectors.csv',names=True,delimiter=',')
        assert len(self.rows)==len(K) and np.max(abs(self.rows['t']-K))<2.1e-6
        self.rows=self.rows.copy()
        assert np.all(np.diff(self['z'])>0)
        self.velocity=interp(self['speed'])
        self.look=interp(self['look'])
        self.rpm=interp(self['rpm'])
        self.open=interp(self['open'])
    def __getitem__(self,key):
        return self.rows[key]
    def get(self,key,blur=0):
        return interp(smooth(self[key],blur))

def response(x,ir):
    """時域的因果脈衝響應。片尾捲回到頭部的部分全在前導秒內。"""
    assert x.ndim==1 and len(ir)<SR
    return np.fft.irfft(np.fft.rfft(x)*np.fft.rfft(np.asarray(ir,dtype='f4'),n=N),n=N).astype('f4')

def modes(x,coeffs):
    t=np.arange(int(SR*.49))/SR
    ir=sum(a*np.sin(TAU*f*t)*np.exp(-t/damp) for f,a,damp in coeffs)
    return unit(response(x,ir))
