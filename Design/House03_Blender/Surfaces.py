"""Synthesize metric, tileable PBR fields for House 03. No external source maps."""
import numpy as np
from PIL import Image
from pathlib import Path
import sys, time, gc
D=Path(__file__).resolve().parent/'Textures'
D.mkdir(exist_ok=True)
N=4096
A=np.arange(N,dtype='f')/N
X=A[None,:];Y=A[:,None]
pi=np.float32(np.pi)
clip=lambda a: np.clip(a,0.,1.)
def noise(w,h=None):
    h=h or w
    cells=rng.standard_normal((h,w),dtype='f')
    if min(w,h)>=N: return cells
    src=Image.fromarray(np.pad(cells,3,mode='wrap'))
    return np.asarray(src.resize((N,N),Image.Resampling.BICUBIC,box=(3,3,3+w,3+h)))
def fb(w,h=None,oct=6,dec=.68):
    a=0; h=h or w
    for i in range(oct):
        a=a+dec**i*noise(min(w<<i,N),min(h<<i,N))
    return a
def save(n,a):
    Image.fromarray(np.ascontiguousarray(a[::-1])).save(D/(n+'.png'),compress_level=2)
def pack(ch): return np.stack([np.clip(i,0,255).astype('uint8') for i in ch],axis=2)
def color(name,c):save(name+'_BaseColor',pack(c))
def relief(name,height,rough,size):
    # central differences in tangent space; height expressed in millimetres
    a=(np.roll(height,1,1)-np.roll(height,-1,1))*(.0005*N/size[0])
    b=(np.roll(height,1,0)-np.roll(height,-1,0))*(.0005*N/size[1])
    z=127.49/np.sqrt(1+a*a+b*b)
    save(name+'_Normal',pack((128+a*z,128+b*z,128+z)))
    save(name+'_Roughness',np.uint8(255*clip(rough)))
    print(name,time.ctime(),flush=True)
def boards(kind):
    width,depth=(4.8,2.1) if kind=='Pine' else (3.1,1.6)
    old=kind=='Timber'
    # Physical knot sites, dark core, gold rim and compressed fibres around each branch
    ky=np.zeros((N,N),'f'); kx=ky.copy();core=ky.copy();halo=ky.copy()
    for j in range(8):
        for i in range(5):
            px=int((i+rng.uniform(.15,.85))*N/5)
            py=int((j+rng.uniform(.08,.92))*N/8)
            r=rng.uniform(.008,.024)
            a=int(N*r*7/width); b=int(N*r*4/depth)
            x=np.arange(-a,a,dtype='f')[None,:]*width/(N*r)
            y=np.arange(-b,b,dtype='f')[:,None]*depth/(N*r)
            m=np.ix_((np.arange(-b,b)+py)%N,(np.arange(-a,a)+px)%N)
            y=y+x*rng.uniform(-.12,.12)
            d=np.sqrt((x*.72)**2+y*y)+.05*np.sin(5*y+x*3)
            f=np.exp(-.17*x*x-.42*y*y)
            ky[m]+=r/depth*1.26*np.tanh(y*2.4)*f
            kx[m]+=f*.07
            core[m]+=clip((1.02-d)*6)+.54*np.exp(-((d-1.24)*15)**2)
            halo[m]+=np.exp(-((d-1.05)*4)**2)+.5*np.exp(-((d-1.57)*6)**2)
    wear=fb(7,12)
    offset=fb(6,25,6,.48)*.00255+noise(5,5)*.0036+noise(43,180)*.00021+noise(1000)*.00006
    v=Y+offset-ky*1.42
    flow=fb(4,23,5,.42)
    grain=v*340+flow*1.5+kx*27+noise(25,180)*.12
    lines=clip((np.sin(grain*2*pi)-.53)*2.25)
    flares=clip((np.sin(grain*.2*pi+.4*flow)-.77)*4)
    g=fb(28,950,4,.78)
    grit=noise(N)
    splinters=fb(23,300,4,.66)
    crack=clip((np.cos((v*108+noise(7,22)*.17)*2*pi)-.956)*28)*clip((fb(9,68,4)-.79)*1.6)
    black=clip((g-2.1)*2.3)
    # Longer season checks lie along the trunk and curve around branches.
    fiss=clip((np.cos((v*33+noise(8,18)*.06)*2*pi)-.986)*96)*clip((fb(7,34,5,.58)-.16)*2.5)
    crack+=fiss*.87
    age=clip(.37+.42*fb(5,32,5)+.1*g+.1*wear)
    grey=clip(age*.85+(.2 if old else .035))
    tone=12*wear+9*splinters+8*g+6*grit-22*lines-10*flares-92*crack-23*black-52*core+50*halo
    h=.133*splinters+.078*g+.026*grit-.16*lines-.14*flares-1.35*crack-.22*black-.7*core+.12*halo
    rough=.68+.11*grey-.0016*tone+.037*wear
    del v,flow,ky,kx,grain,offset,lines,flares,crack,black,core,halo,age
    gc.collect()
    if kind=='Paint':
        chips=clip((fb(24,72,6,.81)+.38*g+.26*grit-2.16)*4)
        exposed=clip((chips+.25*clip((splinters-1.6)*3)))
        for name,base in [('Paint',(101,118,125)),('Linen',(222,206,173)),('Ochre',(69,84,89))]:
            color(name,[(1-exposed)*(base[k]+.586*tone+wear*5)+exposed*(c+tone*.67) for k,c in enumerate((148,121,92))])
        h=.56*h-.38*exposed
        rough=.51+exposed*.2+g*.034+.047*wear
    else:
        base=[134,94,60] if not old else [118,93,74]
        color(kind,[tone+c+grey*w for c,w in zip(base,[0,23,43])])
    relief(kind,h,rough,(width,depth))
def ends():
    x=(X*2)%1-.5; y=(Y*2)%1-.5
    u=x+noise(4)*.017;v=y+noise(4)*.017
    r=np.hypot(u,v)
    a=np.arctan2(v,u)
    bend=fb(14,14,6,.47)
    ring=2*pi*(r*76+1.2*bend+.48*np.sin(7*a)*r+.08*noise(400))
    growth=clip((np.cos(ring)-.42)*2.15)
    ray=clip(np.sin(a*178+r*7)-.68)*3
    fissure=0
    for k in range(9):
        t=k*2*pi/9+noise(2)*.23
        fissure=fissure+clip((.0035-np.abs(np.sin(a-t+.018*noise(38)+.003*noise(240))*r))*560)*clip((r-.34-.11*noise(4))*23)
    g=noise(N)*11+fb(410,780,4)*7+fb(8)*5-128*fissure-51*growth-13*ray-21*np.exp(-10*r)
    color('Rings',[g+i for i in (141,113,87)])
    relief('Rings',.0018*g-.07*growth-.66*fissure,.67-.0012*g,(.72,.72))
def mineral(kind):
    slate=kind=='Zinc'; rock=kind=='Granite'
    f=fb(6,6,8,.77)
    grit=fb(300,300,5,.86)
    sand=noise(N)
    patina=fb(34,34,7,.8)
    vein=clip((.09-abs(f+.084*grit))*10)
    dust=clip((patina*.72+.21*grit+.36*f-1.82)*3.8)
    ochre=clip((fb(10,10,7,.75)+patina*.39-.2)*1.9)
    holes=clip((grit+.34*sand-2.35)*2.1)
    reliefField=.139*f+.092*grit+.048*sand+.089*patina-.43*holes+.29*dust
    if slate:
        stream=fb(5,120,5,.74)
        bloom=clip((stream*.47+f*.39+.3*patina-1.05)*2)
        rust=clip((patina+.52*grit+.32*stream-3.98)*2.4)
        value=2.7*f+1.1*grit+1.2*sand+1.85*stream+1.5*patina
        color(kind,[value+i+7*bloom+rust*j for i,j in zip((86,63,59),(27,15,4))])
        relief(kind,reliefField*.074+.011*stream-.21*rust,.423+.05*bloom+.20*rust+.012*stream,(2.22,2.22))
        return
    elif rock:
        c=(120,110,99);size=(1.32,1.32)
        value=10*f+9*grit+7*sand+9*patina-33*holes+16*vein
        val=[value+i+dust*(38-ochre*j) for i,j in zip(c,(8,31,64))]
        reliefField+=.45*f
    else:
        c=(132,70,44);size=(.86,.86)
        value=7*f+10*grit+5*sand+7*patina-35*holes
        val=[value+i+dust*j for i,j in zip(c,(43,89,107))]
    color(kind,val)
    relief(kind,reliefField,.77-.027*patina+.08*holes,size)
for j,name in enumerate(('Pine','Timber','Paint','Zinc','Granite','Brick','Rings')):
    if len(sys.argv)>1 and name not in sys.argv:continue
    rng=np.random.default_rng(5732+j)
    if j<3:boards(name)
    elif j==6:ends()
    else:mineral(name)
    gc.collect()
