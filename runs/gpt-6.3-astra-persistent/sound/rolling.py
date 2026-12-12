"""輪胎與懸吊。依接地位置、胎紋和柏油狀態逐輪合成。"""
import numpy as np
from dsp import (SR,N,TAU,TIME,K,RATE,interp,noise,colored,curve,wander,
                 stereo_source,shaped,delay,unit,smooth,modes,rms)

# 動態模型和儀表採用相同的有效滾動半徑。
RADIUS=.326
TYRES=('fl','fr','rl','rr')

def strip(car,wheel):
    # 左右車轍各有一條固定的細粒場。前後輪行經同處時會再次激發相同顆粒。
    rng=np.random.default_rng(61373 if wheel[1]=='l' else 446321)
    z=np.interp(TIME,K,car[wheel+'_z'])
    points=(z+23)*4400.
    assert points.min()>=0 and points.max()<4400*540
    pavement=rng.standard_normal(4400*540,dtype='f4')
    slot=points.astype('i4')
    t=(points-slot).astype('f4')
    return unit(pavement[slot]*(1-t)+pavement[slot+1]*t)

def tread(car,rng):
    # 一圈內使用不同節距與胎塊寬度，重複的胎紋不會變成單一純音。
    count=int(rng.integers(58,65))
    d=rng.choice([.82,1.,1.13,1.22],count)
    starts=np.cumsum(d)
    starts/=starts[-1]
    s=np.arange(4096)/4096.
    pattern=0.
    for position,length in zip(starts,d):
        u=((s-position+.5)%1-.5)*count/length
        pattern=pattern+(.92+rng.uniform(-.23,.23))*(np.exp(-np.square(u/.115))-.51*np.exp(-np.square((u-.46)/.17)))
    spin=car.velocity/(TAU*RADIUS*(1.+rng.normal()*.00065))
    angle=(np.cumsum(spin,dtype='f8')/SR+rng.uniform()+.00043*wander(rng,.057))%1.
    return unit(np.interp(angle,np.linspace(0.,1.,len(s)+1),np.r_[pattern,pattern[0]]).astype('f4')-np.mean(pattern))

def knock(car,rng,w):
    # 接縫前後緣通過接地面，再通過避震塔和底盤的衰減共振。
    patch=car[w+'_patch']
    contact=car[w+'_joint']
    edge=smooth(contact,.0027)+.39*np.abs(np.gradient(smooth(patch,.003)))
    force=np.gradient(edge)*RATE
    drive=interp(force)
    f=1.+rng.uniform(-.032,.032)
    thump=modes(drive,[(51*f,.73,.018),(82*f,1.,.022),(117*f,.56,.0091),
                       (191*f,.56,.017),(227*f,.34,.012),(357*f,.61,.007),(523*f,.38,.0055)])
    g=interp(smooth(edge,.008))
    air=colored(rng,[(48,-79),(92,-8),(167,-2),(254,0),(300,-5),(521,-5),(786,-9),
                     (1134,-15),(1610,-13),(2700,-24),(5000,-39),(8800,-60)])
    # 接縫較少的車轍保留較低的能量，個別高峰以橡膠的漸進壓縮限幅。
    return 1.18*np.tanh(thump*.124*rms(force)/5.7)+1.27*air*g

def wheel_sound(car,rng,w):
    joint=car.get(w+'_joint',.024)
    roughness=car.get(w+'_rough',.013)-.395
    wet=car.get(w+'_water',.029)
    patch=car.get(w+'_patch',.019)
    rear=w[0]=='r'
    side=-1 if w[1]=='l' else 1
    # 整體負荷與瞬時砂粒。轉向、車速、車身垂向加速度決定接地壓力。
    load=car.get('rear' if rear else 'front',.014)
    strain=1.+load*.023+.24*joint+.43*roughness+.18*car.get('steer',.2)*side
    pressure=(car.velocity/11.7)**1.49 * np.clip(strain,.64,1.45)
    road=.65*strip(car,w)+.76*noise(rng)
    grain=shaped(road,[(3,-93),(21,-22),(34,-8),(53,-3),(67,-.4),(93,-3.5),
                    (108,-2),(129,-4),(160,-6),(211,-5.8),(273,-9),(335,-14),
                    (460,-16),(730,-19),(972,-24),(1472,-29),(2800,-43),(5300,-61),(12000,-82)])
    frequency=210.3+rng.normal()*3.9
    ring=shaped(road,[(12,-81),(111,-40),(155,-22),(frequency*.91,-9),(frequency*.96,-3),
                (frequency,0),(frequency*1.044,-2.6),(frequency*1.11,-12),(300,-16),
                (366,-13),(432,-12),(589,-22),(881,-36),(1700,-56),(4200,-79)])
    blocks=shaped(tread(car,rng),[(11,-68),(73,-17),(177,-8),(282,-1),(367,0),
                  (439,-5),(780,-13),(1471,-19),(2700,-25),(4800,-53),(12700,-78)])
    tire=grain*(1-.21*patch)+.294*ring+.047*blocks*(1.+.083*wander(rng,.07))
    # 溼路的細高頻比車輪空腔與路面低頻更易受側窗隔絕。
    spray=colored(rng,[(12,-85),(85,-38),(167,-24),(335,-10),(483,-4),(666,-3),(816,-2),
                (1030,-.5),(1472,-2),(1720,-3),(2450,-8),(3440,-12),(4780,-20),
                (6570,-28),(9700,-40),(14800,-56),(19700,-72)])
    flow=curve(wet,.18,.89)
    pickup=np.maximum(.104,.354+1.371*flow+1.14*roughness+.096*wander(rng,.082))
    spray=spray*pickup*(.821 if rear else 1.)*(car.velocity/11.7)**2.69
    sub=knock(car,rng,w)
    # 低頻從底盤傳入，水霧和胎塊的高頻從四個輪拱傳入。
    body=pressure*tire+.97*sub
    exterior=.32*tire*pressure+spray+.5*sub
    y=body+.215*spray
    if rear:
        pan=(-.33 if side<0 else .57)+car.look*.78
        level=.76 if side<0 else .665
        shift=.0056 if side<0 else .00664
    else:
        pan=(-.28 if side<0 else .646)-car.look*.81
        level=1. if side<0 else .83
        shift=.00349 if side<0 else .00467
    return level*stereo_source(delay(y,shift),pan,rear,.91),exterior,sub

def road_sound(car,verbose=False):
    rng=np.random.default_rng(72940)
    rolling=np.zeros((N,2),dtype='f4')
    exterior=[np.zeros(N,dtype='f4') for i in range(2)]
    for i,w in enumerate(TYRES):
        inside,out,hit=wheel_sound(car,rng,w)
        rolling+=inside
        exterior[i%2]+=out
        if verbose:
            print(w, 'wheel, outside, seams, peak',
                  ' '.join(f'{v:.4f}' for v in [rms(inside),rms(out),rms(hit),abs(hit).max()]),flush=True)
    return unit(rolling),[unit(x) for x in exterior]

def shell(car):
    # 避震器動作引起的低頻路感，以及座椅、儀表板收到的極輕微擾動。
    rng=np.random.default_rng(8145)
    y=np.zeros((N,2),dtype='f4')
    for i,key in enumerate(('front','rear')):
        z=car[key]
        body=interp(np.sqrt(smooth(z*z,.036)))
        shock=interp(smooth(abs(z),.012))
        strain=interp(smooth(abs(car['body']),.11))
        movement=.352+.28*body+.134*shock+.47*strain
        rumble=colored(rng,[(6,-93),(19,-16),(32,-2),(47,0),(56,-1.4),
                    (71,-5),(90,-4),(103,-8),(148,-11),(190,-19),(295,-29),(640,-51),(1250,-78)])
        roll=colored(rng,[(6,-86),(29,-21),(44,-11),(78,-1.63),(93,-4),(132,-2),
                    (166,-.36),(210,-5.5),(283,-9),(457,-12),(617,-19),(975,-22),
                    (1300,-21),(1850,-30),(4000,-58),(8000,-80)])
        rattle=colored(rng,[(74,-76),(157,-39),(281,-8),(382,-5),(612,-1),(830,-5),
                    (1153,-3),(1460,-6),(1990,-8),(3176,-12),(6000,-27),(12500,-57)])
        rattle*=curve(shock+.44*body+strain,2.84,5.8)
        s=rumble*movement+.43*roll*(.54+.342*shock)+.19*rattle
        y+=stereo_source(s,.173-.65*car.look if i==0 else -.072+.55*car.look,i==1,spread=.73)
    return unit(y)
