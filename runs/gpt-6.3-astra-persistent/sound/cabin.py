"""由車艙尺寸建立短脈衝響應，另以阻尼模態模擬車內低頻。"""
import itertools
import numpy as np
from dsp import SR,TAU,stereo,unit,rms,shaped,response,modes
from exterior import C

HEAD=np.array([-.355,1.233,0.])
# 車門、地毯、頂篷、後擋及前擋的有效反射平面
BOX=np.array([[-.801,.429,-1.945],[.801,1.499,.808]])
# 反射係數按低頻、高頻分列，頂篷、座椅和地毯吸音較強。
MATERIAL=np.array([[[.63,.62],[.36,.16],[.48,.38]],
                   [[.59,.57],[.48,.26],[.64,.71]]])
EAR=np.array([[-.088,0.,0.],[.088,0.,0.]])
MS=SR/1000.

def images(source,seed):
    rng=np.random.default_rng(seed)
    image=np.asarray(source)
    travel=np.linalg.norm(image-HEAD)
    bands=np.zeros((2,2,int(.157*SR)))
    for order in range(1,5):
        for path in itertools.product(range(6),repeat=order):
            # 平行面反射依序處理，不同軸上相同的鏡像只計一次。
            if any(a==b or a%3>b%3 for a,b in zip(path,path[1:])):
                continue
            spot=image.copy()
            gain=np.ones(2)
            for surface in path:
                sign,idx=divmod(surface,3)
                spot[idx]=2.*BOX[sign,idx]-spot[idx]
                gain*=MATERIAL[sign,idx]
            dist=np.linalg.norm(spot-HEAD)
            amp=gain*travel/max(.24,dist)
            # 後座與頭枕遮住一部分後方高頻。
            if spot[2]<-.38:
                amp*=np.array([.81,.54])
            for ear,location in enumerate(HEAD+EAR):
                d=np.linalg.norm(spot-location)
                crossing=(spot[0]-HEAD[0])*(ear*2.-1.)/dist
                shadow=np.array([1.,1.-.41*max(0.,-crossing)])
                lag=((d-travel)/C+.00059)*SR
                # 曲面玻璃和內飾造成的短散射。
                for off,energy in [(0,1.),(rng.uniform(1.8,4.1),.141), (rng.uniform(6.,11.7),-.084)]:
                    t=max(1.,lag+off)
                    i=int(t)
                    v=(t-i)
                    bands[:,ear,i]+=amp*shadow*energy*(1.-v)
                    bands[:,ear,i+1]+=amp*shadow*energy*v
    # 隨吸收率增加，晚到的高頻反射較快消失。
    for band,rt in enumerate((.119,.066)):
        t=np.arange(bands.shape[2])/SR
        for ear in range(2):
            early=bands[band,ear]
            tail=rng.standard_normal(len(t))*(1.-np.exp(-np.maximum(0,t-.007)*187))
            tail*=10.**(-3.*t/rt)
            early+=tail*.29*np.linalg.norm(early)/np.linalg.norm(tail)
    return bands

def damped(y,origin,seed,level):
    ir=images(origin,seed)
    direct=np.mean(y,axis=1)
    dry=shaped(direct,[(9,0),(271,0),(527,-1.4),(915,-7.1),(1310,-18),
                       (2340,-31),(3400,-51),(19000,-96)],False)
    bright=direct-dry
    # 取與直達聲相關的部分送入兩組鏡像路徑。
    wet=stereo(*[response(dry,ir[0,c])+response(bright,ir[1,c]) for c in range(2)])
    return unit(y+level*unit(wet))

def chamber(x):
    # 第一組車室駐波在長度、寬度和高度各對應一半波長。
    ax=C/(2*np.diff(BOX,axis=0)[0])
    low=modes(x.mean(axis=1),[(ax[2],1.,.017),(ax[0],.93,.014),(ax[1],.74,.011),
                    (np.hypot(ax[0],ax[2]),-.49,.016),(2*ax[2],.47,.013),(2*ax[0],.37,.009)])
    return x+.103*stereo(.98*low,1.02*low)
