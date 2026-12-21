"""Bake the eight Brood Wasteland wildlife sheets with NumPy and Pillow.

Rows use W, NW, NE, E, SE, SW. Frames 0..7 loop, 8..11 collapse.
All positions are 3D map pixels relative to the engine ground anchor.
"""
from math import sin, cos, pi
import wildlife as w
import numpy as np
from PIL import Image

# V2 choices in display order. Engine species uses a different order.
slots = (1,2,3,6,4,5,7,0)
names = ('Moon spring','Brood bulb','Vane stalker','Hookbill','Stilt harvester',
         'Velvet grazer','Furnace slug','Husk crusher')
iv='ffe2a1';br='c87942';pe='e6ac7d';red='b83d30';gold='f99f28';purple='824563';dark='52314a';slate='63576b';blue='568584';mint='95c48c';olive='909453';pink='d46b68';rust='98392c';chalk='dfcbc1';coal='493744'
pal=[(dark,pe,iv),(coal,'a64334',gold),(rust,br,iv),(purple,pink,iv),(slate,pe,gold),(dark,blue,mint),(dark,'a34738',pe),(dark,olive,iv),(coal,br,gold),(purple,slate,chalk)]
pairs=(-1,1)

def shape(i, frame):
    global iris
    a,b,c = pal[(9,1,3,6,5,3,9,6)[i]]
    t = frame*pi/4 if frame<8 else 0
    fall = 0 if frame<8 else (.12,.42,.76,1)[frame-8]
    swing = sin(t)
    hop = (1-cos(t))*.5
    H = (3,3,4,1.4,12,8,3,7)[i]
    rise = (2.5*hop, .32*sin(2*t), .59*swing**2, .38*swing, .42*sin(2*t),
            .67*swing**2, .12*swing, .4*sin(2*t))[i]
    floor = (1.45,1.48,2,0,2.1,2,1.5,2.9)[i]

    def pose(point):
        x,y,z = point
        if fall:
            # Fold the legs first. Roll the upper body and curled tail onto the flank.
            above = max(0,z-H)
            angle = 1.49*fall
            y = y*(1-.37*fall)+above*sin(angle)
            z = z*(1-fall)+fall*(floor+min(0,z-H)*.23)+above*(cos(angle)-1+fall)
            return x+fall*.6,y,max(.32,z)
        if i==6:
            wave = sin(t-.56*x)-sin(-.56*x)
            z += wave*.39
            x += .44*(cos(t-.56*x)-cos(-.56*x))
        return x,y,z+rise

    def B(pt,r,col,light=0):
        w.ball(pose(pt),r,col,light)

    def L(start,end,r,s,col):
        w.limb(pose(start),pose(end),r,s,col)

    def K(col,*points):
        for u,v in zip(points,points[1:]):
            L(u[:3],v[:3],u[3],v[3],col)

    def legs(x,y,z,r,n=2,spread=0):
        stride=(1.34,1.18,2.44,0,2.7,2.48,.78,2.32)[i]
        for k in range(n):
            u=x*(2*k/(n-1)-1)
            q=1 if u>0 else -1
            for s in pairs:
                v=s*y
                phase=t+(k%2)*pi+(pi if s<0 else 0)
                reach=stride*cos(phase)*(1-fall)
                up=max(0,-sin(phase))*min(1.7,stride*.7)
                if i==0:
                    reach = q*(.5-1.6*hop)+s*.24
                    up = rise*.88
                footX=u+reach+q*(spread+fall*1.6)
                footY=v*(1.18+fall*.79)
                knee=(u-q*r+spread*q+reach*.49,v+s*(spread+.2+fall),z*.54+spread+up*.35)
                ankle=(footX,footY,.77*r+up)
                L((u,v*.7,z),knee,r,r*.75,b if k==0 else a)
                B(knee,r*.81,b)
                w.limb(pose(knee),ankle,r*.7,r*.47,a)
                w.limb(ankle,(footX+1.42*r,footY,.43*r+up),r*.51,r*.31,c)
    def body(x,z,r,d,h,col=None):
        B((x,0,z),(r,d,h),col or a)

    def face(x,z,r=2,m=1.5):
     global iris;iris=pose((x+r*.67,r*.98,z+.32))
     body(x,z,r*1.17,r*.91,r,b)
     L((x+.4,0,z-.2),(x+r+m,0,z-r*.45),r*.69,r*.32,c)
     B((x+r+m,0,z-r*.46),r*.34,a)
     for s in pairs:
      L((x-.3,s*r*.59,z+r*.67),(x+r*.86,s*r*.63,z+r*.37),r*.33,.32,c)
      B((x+r*.59,s*r*.78,z+.21),max(.78,r*.4),dark)
      if fall<.42:B((x+r*.67,s*r*.91,z+.32),max(.5,r*.25),'ffc541',.55)
    def ribs(x,z,d,n,gap,col=None):
     for k in range(n):
      l=x+k*gap
      for s in pairs:
       K(col or b,(l,0,z+d*.92,.79),(l-.66,s*d*.94,z+d*.6,.75),(l+.24,s*d*1.08,z-.45,.51))
    def spines(x,z,n,gap,h,lean=-2,col=None):
     for k in range(n):
      l=x+k*gap;u=h*(.62+.38*sin(pi*(k+.5)/n))
      L((l,0,z),(l+lean,0,z+u),min(1.33,gap*.59),.28,col or b)
      B((l+lean,0,z+u),.48,c)
    def ears(x,z,h,lean,d=2):
     for s in pairs:
      L((x,.65*s,z),(x+lean+s*.75,d*s,z+h),1,.34,c)
    def tusk(x,z,d,h):
     for s in pairs:K(c,(x,s*d,z,1.05),(x+1,s*(d+.6),z-h*.69,.69),(x+2.6,s*d,z-h,.28))
    def tail(x,z,end,h,r=1.5):
     K(b,(x,0,z,r),(end+2,1.2+.63*swing,h-.8,r*.59),(end,1.8+1.55*swing,h+.64*swing,.32))
    def fan(x,z,h,tilt=0):
     for k in range(-3,4):
      u=x+k*h*.27+tilt;v=z+h*(1-.055*k*k)
      L((x,0,z),(u,0,v),1.3,.74,b if k%2 else a)
      L((u,0,v),(u-.45,0,v+1),.83,.24,c)
    def claw(x,z,y,r):
     for s in pairs:
      L((x-3,0,z+1),(x,y*s,z),1.1,.85,a)
      B((x,y*s,z),(r*1.26,r*.8,r),b)
      for t in pairs:L((x+r*.6,y*s,z+t*r*.58),(x+2*r,y*s,z+t*.42),.72,.24,c)
    def beads(x,z,r):
     for u,v,h in [(-1,0,0),(.4,-.78,.2),(.58,.8,0),(0,0,1.1)]:
      B((x+u*r,v*r,z+h*r),r,b);B((x+u*r-.2,v*r,z+(h+.82)*r),r*.45,c)

    if i==0:  # Moon spring
        body(-.7,3,3.2,1.8,1.85)
        legs(1.65,1.03,2.52,.72)
        for s in pairs:
            B((-2,1.44*s,2.46),(1.96,1.3,1.94),b)
            L((-3-hop,1.72*s,.7),(.1-hop,1.72*s,.55+hop),.71,.42,c)
        face(2.4,4+.25*swing,1.8,.74)
        K(c,(-3,0,3,1),(-5,0,7,.82),(-2-.76*swing,0,10-.56*hop,.26))
        spines(1,5,2,1.6,3,-2-.6*swing)
    elif i==1:  # Brood bulb
        legs(2.14,1.41,2.6,.68,3,1.25)
        body(-.85,3,3.5,2.13,1.85)
        ribs(-3,3,2,3,1.53)
        face(2.72,3.2+.33*swing,1.58,.85)
        body(-1,5,3.3,2.72,3.54,b)
        ribs(-3,5,2.9,3,2,c)
    elif i==2:  # Vane stalker
        legs(3.54,1.94,4,1.07)
        body(-.45,4.3,5.63,2.7,2.64)
        ribs(-3,4,2.73,3,2)
        for s in pairs:
            B((-3+.6*s*cos(t),1.5*s,4.31),(2.6,1.55,2.6),b)
        h=4.48+.38*swing
        L((3,0,4),(5,0,h),2.21,1.52,b)
        face(6,h,2.12,2)
        tail(-4,4,-12,1.3,2)
        fan(-.4,6,7,-1-.38*swing)
        tusk(7,h,1,2)
    elif i==3:  # Hookbill
        body(-1,1.4,5,2.62,1.94)
        h=9+.46*sin(2*t)
        K(b,(2,0,2,1.72),(2.6,0,h*.74,1.36),(4,0,h,1.2))
        face(4,h,1.57,1.7)
        for s in pairs:
            L((.46,1.77*s,2.18),(-5,2.48*s,3.1+s*.5*sin(t)+.32*(cos(t)-1)),1.12,.52,b)
            L((1,2.4*s,2.45),(-4,2.78*s,3.56+s*.5*sin(t)+.32*(cos(t)-1)),.62,.34,c)
        spines(2,h+1,2,1.4,3,-2)
        L((7,0,h),(7,0,h-3),.83,.24,c)
    elif i in (4,5):  # Stilt harvester and Velvet grazer
        z=H
        h=z+(7 if i==4 else 5)+.52*swing
        if i==4:
            legs(3.9,1.86,z,1.27,3,1.3)
        else:
            legs(3.9,1.86,z,1.04)
        body(-.4,z,6.51,2.83,3.1)
        body(-4,z,2.9,2.6,3.2,b)
        ribs(-3,z,2.88,3,2,c if i==4 else b)
        for s in pairs:
            L((3,1.9*s,z),(5,s,h),1.33,.72,b)
        L((3,0,z),(6,0,h),2.38,1.36,a)
        L((4.8,0,z),(7.2,0,h),.99,.64,c)
        face(6.7,h,2.06,2.6 if i==4 else 1.26)
        tail(-5,z,-9,z+1.6,1.24)
        if i==4:
            beads(-3,z+3,2.45)
            L((9,0,h),(13,0,h-6),.96,.29,c)
            ears(6,h,4,-5)
        else:
            ears(6,h+1,4,-4-.5*swing)
            ribs(-4,z,2.85,3,2,pe)
    else:  # Furnace slug and Husk crusher
        d=4.2 if i==7 else 3.42
        if i==7:
            legs(4.78,d*.68,H,1.93,3,1.33)
        else:
            legs(3.45,d*.68,H,1.24)
        body(-.8,H,d*1.95,d,d+.44)
        x=8 if i==7 else 5.84
        body(x-3,H+1,d,d*.88,d,b)
        ribs(-5,H,d,4,2.5,c if i==7 else b)
        face(x,H+.6+.32*swing,d*.72,1.36)
        if i==6:
            ribs(-5,H,d,5,2)
            spines(-4,H+3,4,2,4,0,red)
            ears(6,H+1,3,2)
        else:
            K(b,(-6,0,7,2.3),(-10,0,13,1.72),(-6,swing,18,1.3),
              (swing,1.4*swing,17,.94),(1+swing,1.4*swing,14+.72*swing,.32))
            claw(8+.59*swing,3+.4*swing,5,3)
            ribs(-6,7,d,5,2.62)

def render(i,frame,angle):
    w.co,w.si=cos(angle),sin(angle)
    w.Z=np.full((256,256),-100.);w.C=np.zeros((256,256,3))
    shape(i,frame)
    C=w.C;Z=w.Z;mask=Z>-99
    def avg(x):return x.reshape(64,4,64,4,-1).mean((1,3))
    seam=(np.roll(Z,-3,axis=0)>Z+1.22)|(np.roll(Z,-3,axis=1)>Z+1.6)
    C[seam]*=.43
    coverage=avg(mask)
    colors=avg(C)/np.maximum(.01,coverage)
    # Keep local material changes at map resolution.
    middle=C[2::4,2::4]
    colors=np.where((middle.sum(2)>0)[:,:,None],.53*middle+.47*colors,colors)
    colors+=np.clip(colors-sum(np.roll(colors,t,axis=k) for k in (0,1) for t in (-1,1))/4,-36,28)*.48
    pix=np.zeros((64,64,4),np.uint8)
    pix[:,:,:3]=np.clip(np.round((colors*1.02-13)/14)*14,[52,28,34],255)
    pix[:,:,3]=np.where(coverage[:,:,0]>.28,255,0)
    xx,yy,zz=iris
    u=int(32+xx*w.co-yy*w.si);v=int(48+(xx*w.si+yy*w.co)*.51-zz*.86)

    # Only emphasize a visible eye. In the receding view the skull can hide it.
    if frame<9 and pix[v,u,3] and angle>-.8:
        for dx,dy in [(0,1),(-1,0),(1,0),(0,-1)]:
            if pix[v+dy,u+dx,3]:
                pix[v+dy,u+dx,:3]=np.maximum([62,33,40],pix[v+dy,u+dx,:3]*.49)
        pix[v,u]=[255,216,101,255]
    y,x=np.indices((64,64))+.5
    u=x-32.7
    v=(y-48.4)*1.95
    rad=(4,4,8,5,7,6,7,10)[i]
    footprint=((w.co*u+w.si*v)/rad)**2+((w.si*u-w.co*v)/(rad*.46+1))**2
    sh=(footprint<1)&(pix[:,:,3]==0)
    pix[sh]=[46,23,33,75] if i!=3 else [136,210,207,130]
    pix[pix[:,:,3]==0]=0
    return Image.fromarray(pix)

def bake(i):
    sheet=Image.new('RGBA',(768,384))
    for angle,east,west in [(.22,3,0),(-pi/3,2,1),(pi/3,4,5)]:
        poses=set()
        for frame in range(12):
            im=render(i,frame,angle)
            assert all(0<x<64 for x in im.getbbox())
            poses.add(im.tobytes())
            sheet.paste(im,(64*frame,64*east))
            sheet.paste(im.transpose(Image.Transpose.FLIP_LEFT_RIGHT),(64*frame,64*west))
        assert len(poses)==12, (names[i],angle)
    sheet.save(w.OUT/f'bro_ashfaun{slots[i]}.bmp')

if __name__=='__main__':
    for i in range(8):
        bake(i)
