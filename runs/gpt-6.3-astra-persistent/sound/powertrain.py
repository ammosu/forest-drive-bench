"""由曲軸角度合成每一次點火、進氣和排氣。"""
import numpy as np
from dsp import (SR,TAU,RATE,interp,curve,wander,stereo_source,
                 shaped,delay,unit,smooth,colored)

def load_at_wheels(car):
    # 坡度、加速度、輪胎滾阻與風阻決定負荷，油門和進氣有短暫的反應時間。
    inc=np.gradient(car['speed'])*RATE
    climb=9.81*np.sin(smooth(car['grade'],.13))
    tractive=inc+climb+.129+.00037*car['speed']**2
    return interp(smooth(curve(tractive,-.28,.796),.199))

def motor(car):
    rng=np.random.default_rng(403626)
    throttle=load_at_wheels(car)
    omega=car.rpm+.74*wander(rng,.088)+1.34*wander(rng,.032)
    # 四缸四行程。每轉兩次點火，累積相位避免轉速變化時出現跳音。
    revolutions=np.cumsum(omega,dtype='f8')/(60*SR)
    fire=revolutions*2+.031
    cycle=np.floor(fire+.24).astype('i4')
    u=(fire-cycle).astype('f4')
    length=int(cycle.max())+1
    strengths=np.array([1.011,.963,1.043,.984],dtype='f4')
    trims=np.array([.0012,-.004,.0022,.0006],dtype='f4')
    drift=(rng.standard_normal(length)*.039).astype('f4')
    spark=(rng.standard_normal(length)*.005).astype('f4')
    impact=strengths[cycle%4]+drift[cycle]
    u-=trims[cycle%4]+spark[cycle]+.014*(1.-throttle)
    # 壓力先陡升，再從汽缸膨脹減弱。排氣脈衝在稍後進入歧管。
    burn=np.exp(-np.square(u/np.where(u<0,.044,.118).astype('f4')))
    pressure=impact*burn
    exhaust=impact*np.exp(-np.square((u-.469)/.085))
    frac=(revolutions%2).astype('f4')
    wobble=.071*wander(rng,.072)+.025*wander(rng,.013)
    # 兩階機腳和車身的阻尼，保留穩定低頻、細微半階及進氣紋理。
    transmission=shaped(pressure,[(6,-120),(18,-69),(28,-14),(41,-5),(49,-2),(58,0),
        (75,-6),(89,-7),(109,-5.9),(128,-7),(148,-7),(181,-10),(200,-12),(253,-14),
        (328,-18),(413,-21),(730,-36),(2100,-63),(16000,-90)])
    lopes=.71*np.sin(TAU*frac+wobble)+np.sin(TAU*frac*.5+.21)*.102
    rotation=np.sin(TAU*frac*2+wobble*.78+.16)+.37*np.sin(TAU*frac*3-wobble*1.17)
    cams=.23*np.sin(TAU*frac*5+1.14*wobble)+.21*np.cos(TAU*frac*9+wobble)+.09*np.cos(TAU*frac*7+wobble*.42)
    # 同步氣閥聲與進氣氣流。氣缸間的差異保持微小，避免整段只剩一個規則的音高。
    induction=colored(rng,[(15,-81),(45,-30),(69,-9),(132,-4),(218,0),(286,-3),(407,-6),
        (654,-15),(760,-12),(1035,-18),(1600,-24),(2400,-35),(5000,-51),(11000,-67)])
    breath=induction*(.79+.13*np.sin(TAU*frac*4+.74)+.17*pressure)
    ticks=colored(rng,[(70,-67),(160,-34),(430,-13),(741,-4),(980,-12),(1370,0),(1880,-2),
        (2900,-8),(3710,-17),(5780,-36),(9600,-58),(18000,-80)])
    valve=unit(ticks*(.142+.61*np.exp(-np.square((u-.231)/.059))+.41*burn)*impact)
    hiss=colored(rng,[(20,-46),(60,-12),(120,-6),(260,-6),(351,-9),(510,-7),(800,-13),
        (1140,-16),(1800,-24),(3400,-32),(7200,-52),(16000,-79)])
    covers=shaped(pressure-exhaust*.22,[(5,-87),(50,-53),(93,-32),(152,-8),(193,-2),(248,-6),
        (302,-3),(417,-1),(602,-7),(870,-14),(1140,-35),(2000,-50),(19000,-90)])
    modulation=.62+.69*throttle+.019*wander(rng,.155)
    dry=(transmission+.144*rotation+.066*lopes+.14*cams)*modulation
    dry+=.124*covers*(.58+throttle)+.38*breath*(.53+throttle)+.238*hiss+.054*valve
    dry=shaped(dry,[(3,-94),(15,-31),(27,-3),(51,0),(72,1.3),(89,-1.3),(137,.8),(179,-1.7),
                    (260,0),(500,-.27),(1400,-2),(2800,-5.5),(7300,-18),(13000,-39)])
    tail=shaped(exhaust,[(10,-93),(33,-27),(47,-2),(67,0),(74,-3),(107,-5.3),(141,-4),(163,-10),
                          (226,-9),(272,-18),(406,-27),(1050,-53),(12000,-87)])
    tail=delay(tail,.00614+.000085*wobble)*(.47+.88*throttle)
    cabin=stereo_source(dry,.244-.79*car.look,spread=.62)
    cabin+=.229*stereo_source(tail,-.143+.83*car.look,True,.54)
    return unit(cabin),throttle
