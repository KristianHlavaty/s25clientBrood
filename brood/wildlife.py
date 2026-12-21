"""Bake Greenland wildlife with Python 3, NumPy and Pillow.

Run this file to regenerate the eight bro_faun BMPs. Each worker renders one
species in isolation. Geometry, joint trajectories and material colors below
are the source of truth. No concept images or external models are needed.

Rows follow Direction (W, NW, NE, E, SE, SW). Columns 0-7 loop while moving,
8-11 collapse in order. Column 0 doubles as idle and 11 holds through fading.
The engine uses the same 32,48 ground anchor for all 64-pixel cells.
"""
from math import sin, cos, pi, sqrt
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'data/RTTR/assets/base'
S = 4
W = 64*S
# Longitudinal, lateral and vertical axes, in map pixels. Fixed orthographic lens.
bone='f5cd95'; ivory='fff0c7'; hide='953f60'; plum='643253'; ink='301932'
amber='ffad35'; orange='f08036'; cyan='409b97'; sea='217477'; rust='b7472c'
def rgb(h):
    return np.array(list(bytes.fromhex(h)),float)
def ball(p,r,c,light=0):
    x,y,z=p
    if isinstance(r,(int,float)):r=(r,r,r)
    x,y=x*co-y*si,y*co+x*si
    u,v=32+x,48+y*.51-z*.86
    dep=.86*y+.51*z
    rx,ry,rz=r
    a=sqrt((rx*co)**2+(ry*si)**2)
    b=sqrt(.51**2*((rx*si)**2+(ry*co)**2)+(.86*rz)**2)
    # Orthogonal projection of an ellipsoid; retain its depth gradient.
    l,k=max(0,int((u-a)*S)),max(0,int((v-b)*S))
    h,j=min(W,int((u+a)*S)+1),min(W,int((v+b)*S)+1)
    if l>=h or k>=j:return
    q=np.s_[k:j,l:h]
    dx=X[q]-u;dy=Y[q]-v
    xx,xy,yy=co/rx,si/rx,co/ry
    A=(xy*.86)**2+(yy*.86)**2+(.51/rz)**2
    m=xx*dx+xy*.51*dy;n=-si/ry*dx+yy*.51*dy;o=-.86*dy/rz
    B=(m*xy+n*yy)*.86+o*.51/rz
    disc=B*B-A*(m*m+n*n+o*o-1)
    w=(np.sqrt(np.maximum(disc,0))-B)/A
    mask=(disc>=0)&(dep+w>Z[q])
    if not mask.any():return
    Z[q][mask]=(dep+w)[mask]
    # Light from upper left, soft cool fill under shell.
    shade=np.clip(.76+.22*np.sqrt(np.maximum(disc/A,0))-.26*dx/a-.43*dy/b+light,.35,1.3)
    col=rgb(c)
    C[q][mask]=(shade[mask,None]*col+[7,1,10])
def limb(a,b,r,s,c,light=0):
    steps=max(2,int(sum((i-j)**2 for i,j in zip(a,b))**.5*1.65))
    for t in range(steps+1):
        f=t/steps
        ball(tuple(i+(j-i)*f for i,j in zip(a,b)),r+(s-r)*f,c,light)
def chain(c,*pts):
    for a,b in zip(pts,pts[1:]):limb(a[:3],b[:3],a[3],b[3],c)
def eye(x,y,z,r):
    for side in (-1,1):
        ball((x,y*side,z),r*1.42,ink)
        if death<.6:ball((x+r*.27,(y+.38*r)*side,z+.08),r,amber,.65)
def legs(length,width,H,R,stride,claw=bone,hop=0):
    for i in (-1,1):
        for s in (-1,1):
            t=phase+i*s*pi/2
            x=length*i;y=width*s
            hip=(x,y,H)
            knee=(x-i*R+stride*.53*sin(t)-i*death*2,y*(1+death*.55),H*.51+lift(t)*.5)
            foot=(x+stride*sin(t)+death*(2.5-i),y*(1.12+death*1.25),R*.36+lift(t)+hop)
            limb(hip,knee,R,R*.63,hide)
            ball(hip,R*1.06,plate)
            limb(knee,foot,R*.65,R*.42,plate)
            limb(foot,(foot[0]+R,foot[1],foot[2]),R*.52,R*.27,claw)
def lift(t):return max(0,cos(t))*strideLift*(1-death)
def animal(a):
    global plate,strideLift
    d=death;f=1-d;w=sin(phase)*f;b=abs(w)
    strideLift=1.4
    if a==0: # Horn Bastion
        H=6.9+.68*b-4.3*d;plate=bone
        legs(5,2.9,H-1.6,2.1,2.65*f)
        ball((0,0,H),(9,4.4,4.9),hide)
        for i in range(4):
            x=-6+3.6*i
            ball((x,2.4*d,H+1.6-1.6*d),(2.77,4.6,3.8+(.6 if i==2 else 0)),[bone,'daaa79',bone,'e4b080'][i])
            limb((x,3*d,H+4-2*d),(x-2,5*d,H+6-4*d),1.75,.15,ivory)
        h=H+1-2.2*d+.35*w
        ball((8,1.3*d,h),(4.1,3.4,3.2),bone)
        ball((11,0,h-1.35),(2.3,2.6,1.9),plum)
        for i in (0,1):
            x=9+i*2.7
            limb((x,0,h+.7),(x+1.65+2*d,0,h+6.45+i*1.8-5.8*d),1.62,.24,ivory)
        eye(9.4,2.87,h,.75)
    if a==1: # Ghost Whisker
        H=3+2*b-1.7*d;plate=ivory
        legs(1.7,1,H-1,.65,1.3*f,hop=1.55*b)
        ball((0,0,H),(3,1.52,1.68),plum)
        for i in (-2,-.55,.9):ball((i,0,H+.43),(.52,1.57,1.45),bone)
        h=H+1-1.3*d
        ball((2.8,0,h),(1.85,1.55,1.72),ivory)
        limb((3,0,h),(4.7,0,h-.95),1,.38,bone)
        eye(3.42,1.37,h,.55)
        for s in (-1,1):
            limb((2.4,.6*s,h+1),(.4+.9*s-w*.55-2*d,2.3*s,h+6.1+1.15*s-5*d),.94,.45,ivory)
            chain('ff889c',(-2,s,H,.48),(-4,s*1.6,H+1.25*s*f,.56),(-7.3,s*2,H+.25+w*s,.42))
    if a==2: # Ember Toad
        H=2.65+2*b-1.9*d;plate='856178'
        legs(2,1.66,H-.5,.82,1.38*f,hop=1.5*b)
        ball((-.5,0,H),(3.9,2.7,2.52),plate)
        ball((2.45,0,H-.55),(2.85,3,2.3+.35*w),orange)
        ball((2,0,H+1.13),(2.8,2.6,1.47),'997d88')
        for s in (-1,1):
            ball((-2.3,s*2.2,H-1.2),1.52,plum)
            limb((2,1.4*s,H+2),(1-d,2*s,H+5.25-2.5*d),.97,.25,bone)
            for i in range(3):ball((-i*1.4,s*1.14,H+2.17-i*.22),.64,bone)
        eye(3.2,2,H+1.3,.57)
    if a==3: # Reef Sail
        H=4.1+.44*b-2.2*d;plate=cyan
        legs(3,2.1,H-.95,1.06,2.1*f)
        chain(sea,(-3,0,H,2.4),(-7,w,H-.9,1.6),(-10,1.7*w,1.55,.95),(-13,2*w,1,.29))
        ball((0,0,H),(6,2.8,2.8),sea)
        for i in range(9):
            x=i-4;top=5+4*sin(pi*(i+1)/10)
            limb((x,0,H+1),(x-1.4,d*top*.84,H+top*(1-.82*d)),1.23,.66,sea if i%2 else cyan)
            ball((x-1.4,d*top*.84,H+top*(1-.82*d)),.69,orange)
        for s in (-1,1):
            for i in range(6):ball((i*1.8-5,s*2.44,H+.2),.55,amber)
        ball((6,0,H+.18),(3.4,2.13,1.95),cyan)
        limb((6,0,H),(9.8,0,H-.5),1.72,.66,bone)
        eye(6.7,1.88,H+.52,.7)
    if a==4: # Coral Buck
        H=10+.7*b-6.7*d;plate=ivory
        legs(4,1.85,H-.9,1.12,2.7*f)
        ball((0,0,H),(6.9,2.5,2.95),'86223e')
        for x in (-5,-3,-1,1,3,5):
            for s in (-1,1):
                limb((x,0,H+2.6),(x-.6,s*2.35,H),.75,.58,ivory)
                limb((x-.6,s*2.35,H),(x+.5,s*1.7,H-2.24),.58,.44,bone)
        h=H+5.25-6*d+.48*w
        x=6+2.6*d
        limb((4,0,H),(x,0,h),2.33,1.3,hide)
        limb((4.8,0,H-.5),(x+.8,0,h),1.2,.73,ivory)
        ball((x+.4,0,h),(2.6,1.7,1.56),ivory)
        limb((x+1,0,h),(x+3.45,0,h-1.42),1.38,.66,bone)
        eye(x+1.25,1.47,h,.64)
        for s in (-1,1):
            def tip(i,j,k,r):return (x+i-d*k*.78,s*j+d*k*.84,h+k*(1-.83*d),r)
            chain('dd433c',tip(0,.7,1,.97),tip(-2,3,3,.83),tip(-6,5,4,.72),tip(-9,6,6,.68),tip(-10,6,8,.42))
            for i in range(3):
                chain('ff5343',tip(-2-i*2,3+i,3+i*.5,.68),tip(-1-i*2,4+i,6+i*.6,.5),tip(-1.6-i*2,5+i,7+i*.52,.49))
    if a==5: # Copper Crane
        H=7.6+.75*b-5.3*d
        for s in (-1,1):
            t=phase+s*pi/2
            chain(orange,(0,s,H,1.09),(-1+sin(t)*f-1.6*d,1.38*s,H*.5,.84),(2.45*sin(t)*f+3*d,s*(1.8+d*2),.55+lift(t),.69),(2.45*sin(t)*f+1.8+3*d,s*(1.8+d),.39+lift(t),.4))
        ball((0,0,H),(4.66,2.63,2.43),rust)
        for s in (-1,1):
            for i in range(4):
                limb((1-i*1.55,1.48*s,H+1.1),( -2-i*1.95,s*(2.5-i*.45),H-1.1-i*.6+w*.4),1.24,.39,orange if i%2==0 else rust)
        h=H+6-6.1*d+.44*w;x=4+3.8*d
        chain(orange,(2,0,H,1.8),(3+2*d,0,(H+h)*.5,1.1),(x,0,h,1.06))
        ball((x,0,h),(1.96,1.33,1.38),orange)
        limb((x,0,h),(x-3,0,h+1.12),1,.21,rust)
        limb((x+1,0,h),(x+4.7,0,h-1.12),1.12,.42,bone)
        eye(x+.5,1.17,h+.24,.48)
    if a==6: # Lantern Float
        H=2+.35*w-1.5*d
        ball((-.65,0,H),(4.25,2.7,2.1),'bd5060')
        for s in (-1,1):
            for i in range(3):
                x=1-i*1.7
                ball((x,s*1.6,H+.35),(.99,1.25,1.65),orange)
                limb((x,s*1.7,H),(x+1.1*cos(phase)*f,s*(3.15+.7*w),.26),.71,.41,hide)
        x=3.12+1.65*d+.48*cos(phase)*f;h=H+4.38-3.68*d
        chain('ce5153',(2,0,H,1.52),(2.4+d,0,(h+H)*.5,.9),(x,0,h,1.1))
        ball((x,0,h),(1.82,1.43,1.29),orange)
        limb((x+1,0,h-.3),(x+3,0,h-.61),.81,.42,amber)
        eye(x+.71,1.1,h,.49)
    if a==7: # Moss Shag
        H=5.8+.52*b-3.85*d;plate=bone
        legs(3,2,H-1.5,1.3,1.7*f)
        ball((0,0,H),(6.55,3.8,4.14),sea)
        for s in (-1,1):
            for i in range(9):
                x=i*1.36-5.5
                c=['29816d','64ad83','195755'][i%3]
                chain(c,(x,s+2.6*d,H+3.25-1.6*d-abs(x)*.24,1.21),(x-.6,(3+.8*d)*s,H+.52,1.13),(x-1+w*.55+1.3*d,(3.85+1.7*d)*s,H-2.35-(i%3)*1,.47))
        h=H-.26-1.53*d
        ball((5.72,0,h),(2.9,2.5,2.6),plum)
        for s in (-1,1):
            chain(ivory,(8,0,h-.3,.63),(5.5,1.8*s,h+2,1.09),(4,3.4*s,h+2.66,.79),(5,4*s+2*d,h+5.5-2*d,.4))
        eye(7.5,1.85,h+.31,.61)

Y,X=(np.indices((W,W))+.5)/S
def frame(a,d,i):
    global C,Z,phase,co,si,death
    phase=i*pi/4 if i<8 else 0
    death=0 if i<8 else [.13,.42,.8,1][i-8]
    angle=[0,-pi/3,pi/3][d]
    co,si=cos(angle),sin(angle)
    C=np.zeros((W,W,3));Z=np.full((W,W),-100.)
    animal(a)
    mask=Z>-99
    edge=mask.copy()
    for axis in (0,1):
        for offset in (-2,2):
            edge&=np.roll(mask,offset,axis)
    C[mask&~edge]*=.57
    # Draw fine ink seams where foreground armor occludes a deeper surface.
    seam=mask & ((np.roll(Z,-3,axis=0)>Z+1.28)|(np.roll(Z,-3,axis=1)>Z+1.65))
    C[seam]*=.47
    def avg(v):return v.reshape(64,S,64,S,-1).mean((1,3))
    coverage=avg(mask)
    pixels=np.zeros((64,64,4),np.uint8)
    colors=avg(C)/np.maximum(.01,coverage)
    pixels[:,:,:3]=np.clip(np.round((colors*1.14-15)/12)*12,0,255)
    pixels[:,:,3]=np.where(coverage[:,:,0]>.27,255,0)
    y,x=np.indices((64,64))+.5
    u=x-32.7;v=(y-48.4)*1.95
    rad=[10,4,4,8,7,5,5,7][a]
    footprint=((co*u+si*v)/rad)**2+((si*u-co*v)/(rad*.46+1))**2
    sh=(footprint<1)&(pixels[:,:,3]==0)
    outline=np.zeros_like(sh)
    for axis in (0,1):
        for step in (1,-1):
            outline |= np.roll(pixels[:,:,3]>0,step,axis)
    rim=outline&(pixels[:,:,3]==0)
    pixels[sh]=[0,0,0,64] if a!=6 else [136,210,207,130]
    pixels[rim]=[30,12,30,118]
    pixels[pixels[:,:,3]==0]=0
    return Image.fromarray(pixels)
def bake(a):
    sheet=Image.new('RGBA',(768,384))
    for k,(east,west) in enumerate([(3,0),(2,1),(4,5)]):
        for i in range(12):
            im=frame(a,k,i)
            assert all(0<x<64 for x in im.getbbox())
            sheet.paste(im,(64*i,64*east))
            sheet.paste(im.transpose(Image.Transpose.FLIP_LEFT_RIGHT),(64*i,64*west))
    # Catch clipped silhouettes, repeated poses or mismatched mirrored views.
    for direction in range(6):
        def row(index):
            return [sheet.crop((x, index * 64, x + 64, index * 64 + 64))
                    for x in range(0, sheet.width, 64)]
        poses = row(direction)
        assert len({pose.tobytes() for pose in poses}) == 12
        opposite = row((3 - direction) % 6)
        for left, right in zip(poses, opposite):
            assert left.transpose(Image.Transpose.FLIP_LEFT_RIGHT).tobytes() == right.tobytes()
    sheet.save(OUT/f'bro_faun{a}.bmp')
    return a
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(6) as pool:
        list(pool.map(bake,range(8)))
