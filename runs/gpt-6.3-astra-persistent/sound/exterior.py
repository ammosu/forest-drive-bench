"""車窗外的風場，和來自場景中實際物件的路面聲反射。"""
import numpy as np
from dsp import (SR,N,TIME,K,RATE,interp,noise,colored,curve,wander,stereo_source,
                 stereo,shaped,delay,unit,smooth,rms)

C=343.
STRIDE=SR//RATE

def geometry(car,obj):
    """接收時間取自聆聽者。解算較早的發聲位置，移動會自然產生都卜勒效應。"""
    kind=int(obj['type'])
    z=obj['z']
    r=obj['radius']
    h=obj['height']
    span=16.5 if kind==1 else 13.
    lo,hi=np.searchsorted(car['z'],[z-span,z+span])
    if hi-lo<2:
        return
    sel=slice(lo,hi)
    x=obj['x']-car['x'][sel]
    y=obj['y']-car['y'][sel]
    z=z-car['z'][sel]
    yaw=car['yaw'][sel]
    vehicle=yaw-car['look'][sel]
    cc=np.cos(vehicle)
    ss=np.sin(vehicle)
    side=1 if np.median(x*cc-z*ss)>0 else -1
    # 表面位置、直射範圍與遮蔽。軌面與標誌牌在視角很斜時迅速變窄。
    if kind==0:
        cover=curve(r,.028,.18)
        width=np.sqrt(r/.2)*.48
        radius=.81*r
        zangle=1.
    elif kind==1:
        cover=curve(y+h,-3.14,-.61)
        width=.59*np.sqrt(min(1.88,r)*min(h,1.82))
        radius=min(2.47,r*.73)
        y+=h*.4
        zangle=.87
    elif kind==2:
        cover=1.
        width=.79
        radius=0.
        zangle=1.65
    else:
        cover=1.
        width=.47
        radius=0.
        zangle=1.25
    distance=np.sqrt(x*x+y*y+z*z)
    direct=np.maximum(1.9,distance-radius)
    if direct.min()>span-1.:
        return
    direction=(x*np.cos(yaw)-z*np.sin(yaw))/distance
    axial=(x*ss+z*cc)/distance
    # 發聲點在車身兩側的路面。前後軸已取其輪拱噪音的加權平均。
    offset=.355+side*.7585
    dx=x-offset*cc-.14*ss
    dz=z+offset*ss-.14*cc
    dy=y+1.14
    velocity=car['speed'][sel]
    angle=car['grade'][sel]
    delay=2*direct/C
    for _ in range(3):
        v=velocity*delay
        leg=np.sqrt((dx+v*ss)**2+(dz+v*cc)**2+(dy+v*angle)**2)
        delay=(np.maximum(1.31,leg-radius)+direct)/C
    fade=curve(direct,span-1.,span*.6)*curve(abs(z),span-.1,span*.7)
    view=(.17+.83*np.maximum(0.,1.-axial**2))**zangle
    gain=cover*width*fade*view/np.power(1.+np.square(direct/3.34),.991)
    if gain.max()<.001:
        return
    return lo,hi,side,direction,gain,delay

def echo_field(car,outside,verbose=False):
    # 硬表面、針葉覆蓋的木質表面和指示牌的反射特性略有差異。
    source=[]
    for x in outside:
        reflected=shaped(x,[(25,-60),(75,-16),(178,-4),(244,-5),(400,-2),(710,0),
                           (1150,-.9),(2200,-3),(3460,-7),(5400,-14),(15000,-28)])
        wood=shaped(reflected,[(128,-1),(375,-.6),(575,0),(930,-2.2),(1760,-5.7),
                           (3100,-7.8),(5300,-12),(12500,-17)],False)
        source.append([wood,reflected,wood,reflected])
    # 均方和近似處理岩塊重疊，在密集岩壁中限制反射能量。
    field=np.zeros((len(K),2),dtype='f8')
    paths=[]
    bins=np.zeros(4,dtype=int)
    for obj in car.objects:
        trace=geometry(car,obj)
        if trace is None:
            continue
        lo,hi,side,direction,gain,d=trace
        kind=int(obj['type'])
        idx=int(side>0)
        bins[kind]+=1
        field[lo:hi,idx]+=gain**2
        paths.append((kind,idx,lo,hi,direction,gain,d))
    pressure=np.sqrt(field)
    bound=1./np.sqrt(1.+field/.34**2)
    buffer=np.zeros((N,2),dtype='f4')
    ramp=np.arange(0,STRIDE,dtype='f8')/STRIDE
    def expand(x):
        return (x[:-1,None]+np.diff(x)[:,None]*ramp).ravel()
    for kind,idx,lo,hi,direction,amp,d in paths:
        x=source[idx][kind]
        sl=slice(lo*STRIDE,(hi-1)*STRIDE)
        n=sl.stop-sl.start
        gain=amp*bound[lo:hi,idx]
        for ear,sign in enumerate((-.5,.5)):
            pos=np.arange(n,dtype='f8')+sl.start-expand(d-sign*.00054*direction)*SR
            np.clip(pos,0.,N-2.,out=pos)
            t=pos.astype('i4')
            frac=(pos-t).astype('f4')
            wave=x[t]+(x[t+1]-x[t])*frac
            pan=1.+.61*sign*direction
            buffer[sl,ear]+=wave*expand(gain*pan).astype('f4')
    # 經過關閉的側窗及車門。車外不直接混入車內的乾聲。
    returns=shaped(buffer,[(31,-39),(73,-11),(163,0),(289,-1.6),(587,-3),
                          (980,-4),(1410,-6),(2490,-8),(4360,-15),(7200,-24),(16300,-45)])
    if verbose:
        print('reflections by object',bins.tolist())
        print('max field',pressure.max(axis=0).round(3),'channel RMS',np.sqrt(np.mean(returns**2,axis=0,dtype='f8')).round(3))
        print('path delay (ms)',np.round(1000*np.array([min(d.min() for *_,d in paths),max(d.max() for *_,d in paths)]),2))
    return returns,pressure

def wind(car,crowd):
    """低速、關窗的風切和通風口底噪。湖面側較開闊，林內有短促遮蔽。"""
    rng=np.random.default_rng(284411)
    # 霧氣的漂移向量與槭葉所受的陣風共用畫面的風向和空間相位。
    # 將風速轉到座艙座標，分開計算迎風和穿越側窗的氣流。
    heading=car.get('yaw')-car.look
    sx=np.sin(heading)
    cz=np.cos(heading)
    gust=interp(.531*np.sin(1.791*K+.219*car['z']))
    wx=.439+gust+.28*wander(rng,.56)+car.open*(.77+.48*wander(rng,.84))
    wz=.152+.39*wander(rng,.58)+.23*wander(rng,.13)
    crosswind=wx*cz-wz*sx
    air=car.velocity-(wx*sx+wz*cz)
    pressure=(air/11.7)**2.62
    front=colored(rng,[(7,-100),(19,-34),(32,-11),(55,-3),(87,-1),(112,-1.6),
              (167,-5.7),(210,-7.1),(331,-12),(425,-13),(762,-16),(1210,-19),
              (1732,-24),(2491,-25),(4500,-35),(8300,-49),(19000,-73)])
    buffeting=front*pressure*(.91+.095*wander(rng,.115)+.035*wander(rng,.02)+.094*crosswind)
    y=stereo_source(buffeting,.16-.82*car.look,spread=.59)
    for idx,side in enumerate((-1.,1.)):
        # 車外後視鏡和 A 柱尾流起伏。路側轉為岩壁時少許遮風。
        shelter=interp(smooth(curve(crowd[:,idx],.06,.38),.082))
        random=.075*wander(rng,.23)+.053*wander(rng,.058)+.034*wander(rng,.0081)
        v=pressure*np.maximum(.22,1.+random-.15*shelter-side*.224*crosswind)
        turbulent=colored(rng,[(3,-98),(28,-36),(57,-23),(97,-13),(160,-9),
                 (251,-3),(315,-2),(419,-5),(583,-4),(732,-6),(1188,-9),
                 (1690,-12),(2610,-16),(3261,-19),(4680,-23),(7190,-31),(13290,-53)])
        leak=colored(rng,[(53,-65),(270,-26),(578,-12),(780,-4),(1064,-2),
                 (1740,-5),(2200,-8),(3040,-12),(4988,-15),(6700,-20),
                 (8300,-29),(12300,-36),(17800,-50)])
        sidewind=v*(.52*turbulent+.173*leak*(1.+.088*wander(rng,.126)))
        y+=(.91 if side<0 else .77)*stereo_source(sidewind,side*.93-.31*car.look,spread=1.04)
    # 安靜的車內出風口，不跟隨車速。左右兩路是各自不同的氣流。
    for a in [-.39,.533]:
        fan=colored(rng,[(43,-61),(133,-19),(311,-4),(381,-3),(562,0),(862,-3),(1211,-5),
                 (1646,-7),(2244,-9),(3186,-12),(4619,-17),(7623,-25),(12300,-38),(18900,-63)])
        y+=.085*stereo_source(fan,a-car.look,spread=.87)
    return unit(y)
