"""Bake Frostbloom wildlife with NumPy and Pillow. Use the same projection as Greenland."""
import wildlife as w
from math import cos, sin, pi
import numpy as np
from PIL import Image

slots=(1,2,3,6,4,5,7,0)
names=('Lantern mouse','Frost ant','Crest roadrunner','Ribbon neck',
       'Hoarfrost elk','Rose flamingo','Masked raccoon','Feathered ice T. rex')
pairs=(-1,1)
dark='423b52'
def shape(i,frame):
 a,b,c=('41516b 8fb5cc f9f6ec','493e58 ab5870 f9c9b5','41516b 8fb5cc f9f6ec',
        '403d55 71799c afdae2','553846 c36c69 ffe5bd','553846 c36c69 ffe5bd',
        '514154 b98c79 fff1df','36506a 72afc4 edf8fa')[i].split()
 fall=0 if frame<8 else (.12,.42,.76,1)[frame-8]
 t=frame*pi/4 if not fall else 0
 swing=sin(t)
 hop=(1-cos(t))*.5
 def pose(p):
  if not fall:return p
  # Fold the legs, then rotate the upper body over the spine toward the flank.
  x,y,z=p
  H=(2.5,3,6,1.6,9,8,4.5,10)[i]
  floor=(1.34,1.34,1.9,.45,2.4,1.9,2.35,2.75)[i]
  above=max(0,z-H)
  return (x+fall*.52,y*(1-.26*fall)+above*sin(fall*1.52),
          max(.26,min(z,H)*(1-fall)+floor*fall+above*cos(fall*1.52)-y*.48*fall))
 def B(p,r,color,light=0):w.ball(pose(p),r,color,light)
 def L(u,v,r,s,color):w.limb(pose(u),pose(v),r,s,color)
 def K(color,*pts):
  for u,v in zip(pts,pts[1:]):L(u[:3],v[:3],u[3],v[3],color)
 def body(x,z,r,d,h,col=None):B((x,0,z),(r,d,h),col or a)
 def face(x,z,r=2,m=1.5):
  global iris;iris=(x+r*.67,r*.98,z+.32)
  body(x,z,r*1.17,r*.91,r,b)
  L((x+.4,0,z-.2),(x+r+m,0,z-r*.45),r*.69,r*.32,c)
  B((x+r+m,0,z-r*.46),r*.34,a)
  for s in pairs:
   L((x-.3,s*r*.59,z+r*.67),(x+r*.86,s*r*.63,z+r*.37),r*.33,.32,c)
   B((x+r*.59,s*r*.78,z+.21),max(.78,r*.4),dark)
   if frame<8:B((x+r*.67,s*r*.91,z+.32),max(.5,r*.25),'ffc541',.55)
 def ribs(x,z,d,n,gap,col=None):
  for k in range(n):
   l=x+k*gap
   for s in pairs:
    K(col or b,(l,0,z+d*.92,.79),(l-.66,s*d*.94,z+d*.6,.75),(l+.24,s*d*1.08,z-.45,.51))
 def ears(x,z,h,lean,d=2):
  for s in pairs:
   L((x,.65*s,z),(x+lean+s*.75,d*s,z+h),1,.34,c)
 def claw(x,z,y,r):
  for s in pairs:
   L((x-3,0,z+1),(x,y*s,z),1.1,.85,a)
   B((x,y*s,z),(r*1.26,r*.8,r),b)
   for t in pairs:L((x+r*.6,y*s,z+t*r*.58),(x+2*r,y*s,z+t*.42),.72,.24,c)
 def plume(x,z,dx,dz,n=5,col=None):
  for k in range(n):
   t=k/(n-1)-.5
   end=(x+dx-t*dz*.86,t*2,z+dz+t*dx*.86)
   L((x,0,z),end,1.38,.29,col or (b if k%2 else c))
 if i<4:
  # Resume from the resting pose for the collapse, without a residual stride.
  gait=0 if fall else t
  wave=sin(gait)
  bounce=(1-cos(gait))*.5
  def scamper(x,y,z,r,n,spread,lift):
   for k in range(n):
    u=x*(2*k/(n-1)-1)
    q=1 if u>0 else -1
    for s in pairs:
     # A six-legged alternating tripod or a bound with offset forefeet.
     v=s*y
     step=s*(-1)**k if n==3 else q
     travel=step*((1.17*wave+.34*bounce) if n==3 else 1.21*wave)
     f=u+s*r*1.1+q*spread+travel-q*fall*.74
     up=lift+max(0,step*sin(gait))*.76+fall*.97
     knee=(u-q*r+spread*q+travel*.48,v+s*(spread+.2+fall*.61),z*.54+spread+up*.36)
     L((u,v*.7,z),knee,r,r*.75,b if k==0 else a)
     B(knee,r*.81,b)
     K(a,(*knee,r*.7),(f,v*1.18,.85*r+up,r*.47),(f+.8*r,v*1.18,.44*r+up,r*.42))
     L((f,v*1.18,.5*r+up),(f+1.55*r,v*1.18,.42*r+up),r*.5,r*.31,c)
 if i==0: # Lantern mouse
  rise=1.48*bounce
  z=2.5+rise
  head=2.9+rise+.26*wave-.62*fall
  body(0,z,3.4,1.6,1.6,b)
  scamper(2.176,1.104,z,.65,2,0,max(0,rise-.41))
  L((1.632,0,z),(2.8,0,head),1.328,1.148,a)
  face(2.8,head,1.4,.64)
  for s in pairs:B((2+.22*wave,s*1.22,head+1.45),1.3,b)
  tip=(-7-.53*wave+1.2*fall,1.15*wave,7+.73*bounce-.84*wave-3.1*fall)
  K(a,(-2,0,z+.5,.63),(-6,.54*wave,4+.96*bounce-.46*wave-1.6*fall,.58),(*tip,.38))
  B(tip,1,c)
 if i==1: # Frost ant
  pulse=.38*wave**2+.13*bounce
  body(-2,3+pulse+.36*wave,2,1.67,1.81,b)
  body(0,3+pulse,1,1,1)
  scamper(2,1,3+pulse,.63,3,1,0)
  head=3+pulse-.28*wave-.61*fall
  face(2,head,1.59,.23)
  for s in pairs:
   probe=s*wave+.78*bounce
   K(c,(2,s,head+1,.72),(3,2*s,head+2.8+.51*probe-.85*fall,.54),
       (5+.72*probe,3*s,head+4+.66*probe-2.44*fall,.25))
  claw(3+.15*wave,head-1+.52*fall,1.2+.22*wave+.24*bounce,.71)
 if i==2: # Crest roadrunner
  z=6+.84*wave**2
  body(-1,z,4,2.28,2.64,b)
  for s in pairs:
   stride=1.6*s*cos(gait)*(1-fall)
   lift=max(0,-s*wave)*2.22+fall*2.9
   u=-1+stride
   K(a,(-1,s*1.2,z,1),(u+.38*lift,s*1.2,z*.44+.48*lift,.67),
     (u-.48*lift,s*1.2,.7+lift,.48),(u+1.6-.48*lift,s*1.2,.58+lift,.41))
  reach=.48*wave+2.32*fall
  h=z+9+.26*wave-5.22*fall
  K(a,(1,0,z+1,1.42),(3+reach*.51,0,z+6-2.7*fall,1.12),(2+reach,0,h,.94))
  face(3+reach,h,1.6,2)
  plume(2+reach,h+1,-4,2-.73*wave-1.2*fall)
  plume(-3,z,-5,2+.98*wave-1.7*fall)
 if i==3: # Ribbon neck
  rise=.4*wave
  z=8+rise-.36*bounce-2.8*fall
  x=2.6+.58*wave+1.6*fall
  body(-1,1.6+rise,4.3,2.31,1.55)
  K(b,(1,0,1.5+rise,1.7),(1.6-.33*wave+.66*fall,0,z*.8,1.22),(x,0,z,1.36))
  face(x,z,1.58,2)
  ears(x-.6,z,3-.32*bounce-1.82*fall,-2-.48*wave)
  plume(-2,2+rise,-4,2-.91*wave+.44*bounce-1.44*fall)


 # The diagonal leg pairs share phase. Feet stay on the ground through stance.
 def trot(x,y,h,r,stride,lift):
  for q in pairs:
   for s in pairs:
    u=q*x; v=y*s
    step=q*s*cos(t)*stride*(1-fall)
    up=max(0,-q*s*swing)*lift*(1-fall)
    knee=(u-q*r+step*.38-q*(up*.44+r*fall),v+s*(.2+.67*fall),h*.54+up*.62)
    f=u+step-q*fall*2.3
    z=.44*r+up+fall*h*.29
    L((u,v*.7,h),knee,r,r*.75,b if q<0 else a)
    B(knee,r*.81,b)
    K(a,(*knee,r*.7),(f,v*1.18,z+.41*r,r*.47),(f+.8*r,v*1.18,z,.42*r))
    L((f,v*1.18,z+.06*r),(f+1.55*r,v*1.18,z-.02*r),r*.5,r*.31,c)
 if i==4:
  h=9+.76*swing**2*(1-fall)
  trot(3.9,1.9,h,1.21,2.52,2.1)
  body(0,h,6.1,2.81,2.8)
  dx=.29*sin(2*t)*(1-fall)+1.85*fall
  z=h+4+.32*sin(2*t)*(1-fall)-4.5*fall
  K(b,(3,0,h,2.58),(5+.72*dx,0,z-1,1.86),(7+dx,0,z,1.6))
  face(7+dx,z,2.12,2)
  for s in pairs:
   K(c,(6+dx,s,z+1,1.21),(5+dx,3*s,z+4,.91),(-1+dx,s*4,z+7,.6),(1+dx,4*s,z+9,.23))
   for k in range(3):
    L((5+dx-2.1*k,s*(3+k*.32),z+3+k),(4+dx-2.1*k,s*(3+k*.32),z+6+k),.69,.2,b)
  ribs(-4,h,3,5,1.85)
  plume(4,h,-2-.6*swing*(1-fall),-4+fall)
 if i==5:
  h=8+.59*swing**2*(1-fall)
  body(-1,h,3.78,2.45,2.78,b)
  for s in pairs:
   x=-1+s*cos(t)*2.43*(1-fall)
   up=max(0,-s*swing)*(1-fall)
   ankle=x-2.6*fall
   f=.7+2.67*up+fall*2.6
   K(a,(-1,s*1.27,h,.77),(x-up*2.13-1.6*fall,s*1.27,h*.44+1.8*up,.516),
     (ankle,s*1.27,f,.37),(ankle+1.6,s*1.27,f-.12-up*.69,.41))
  dx=.53*sin(2*t)*(1-fall)+4.8*fall
  z=h+8-.34*sin(2*t)*(1-fall)-8.8*fall
  K(b,(1,0,h,1.51),(3+dx*.44,0,(h+z)*.5,.91),(2+dx,0,z,.91))
  face(3+dx,z,1.51,2.1)
  L((6+dx,0,z-1),(6+dx,0,z-3),.79,.27,a)
  plume(-2,h+1,-4,1-.56*swing*(1-fall))
 if i==6:
  h=4.5+.51*swing**2*(1-fall)
  trot(3.2,2.07,h,1,1.86,1.21)
  body(0,h,5,3,3,b)
  z=h+.5+.26*sin(2*t)*(1-fall)-1.2*fall
  L((2.4,0,h),(4,0,z),2.49,1.64,a)
  face(4,z,2,1.64)
  ears(4,z+1,2,-1)
  y=1.44*swing*(1-fall)
  bend=.62*sin(t-.42)*(1-fall)
  mid=(-7,y,h+3.5-2.7*fall)
  tip=(-9-.72*fall,1.73*y,4+bend-1.55*fall)
  K(b,(-3,0,h+.5,1.9),(*mid,1.73),(*tip,1.39),(-8-fall,2*y,2+bend,1))
  B(mid,1.84,c)
  B(tip,1.33,a)
  body(4,z-.5,1.89,2.26,.94,a)
 if i==7:
  global iris
  h=10+.79*swing**2*(1-fall)
  r=2.53
  for s in pairs:
   x=s*2.9*cos(t)*(1-fall)
   up=max(0,-s*swing)*(1-fall)
   foot=x-1-2.1*fall
   f=.68+2.4*up+3.2*fall
   K(a,(-2,s*1.6,h,r),(x*.78+.61+1.25*up,s*2,h*.59+up*1.42,r*.75),
     (x-2-2*fall,s*2,h*.31+1.72*up+1.3*fall,r*.48),(foot,s*2,f,r*.34),(foot+2.6,s*2,f-.18-.62*up,.3))
   B((-1+.48*x,s*2,h*.8),(r*1.12,r*.69,r*1.26),b)
   L((3,s,h),(4.5-.53*s*swing*(1-fall)-1.25*fall,2*s,h-2),.75,.41,c)
  body(-1,h,6.5,3.42,3.26)
  tail_y=1.84*swing*(1-fall)
  tail_z=.84*sin(2*t)*(1-fall)-2.9*fall
  K(a,(-3,0,h,3.1),(-9,tail_y*.43,9+.53*tail_z,1.9),(-15,tail_y,11+tail_z,.48))
  for k in range(5):
   q=k/4-.5
   L((-10,tail_y*.54,10+tail_z*.64),(-16-q*1.72,tail_y+q*2,12+tail_z-q*5.16),1.38,.29,b if k%2 else c)
  z=h+6+.37*sin(2*t)*(1-fall)-6*fall
  K(b,(2,0,h,3.2),(4,0,z-2,2.75),(6,0,z,2.55))
  for k in range(6):
   plume(4-k*1.65,z-2-k*.69+(h+6-z)*k/5,-3.6,4-k*.24+.28*sin(2*t-.43*k)*(1-fall),4)
  for s in pairs:
   for k in range(5):
    L((2-k,s*2.9,h+1),(-k,s*3.5,h-2+k*.24),.83,.21,c if k%2 else b)
  body(7,z,4,2.98,3,b)
  body(10,z,3.6,2.31,1.85,b)
  jaw=.45*hop*(1-fall)+.37*fall
  body(10,z-2.2-jaw*.45,3.39,2.15,1.01+jaw*.45,'823d59')
  body(9.6,z-3.24-jaw,3.67,1.94,.76,c)
  for s in pairs:
   for k in range(4):L((9+k,2.1*s,z-1),(9+k,2.13*s,z-2.58),.52,.23,c)
   L((5,2.25*s,z+2),(9,2.2*s,z+1.1),1.09,.33,c)
   B((7.7,s*2.9,z+.75),.99,a)
  iris=(7.8,2.96,z+.8)

def render(i,frame,angle):
    w.co,w.si=cos(angle),sin(angle)
    w.Z=np.full((256,256),-100.);w.C=np.zeros((256,256,3))
    shape(i,frame)
    C=w.C;Z=w.Z;mask=Z>-99
    def avg(x):return x.reshape(64,4,64,4,-1).mean((1,3))
    seam=(np.roll(Z,-3,axis=0)>Z+1.22)|(np.roll(Z,-3,axis=1)>Z+1.6)
    C[seam]*=.68
    coverage=avg(mask)
    colors=avg(C)/np.maximum(.01,coverage)
    # Keep local material changes at map resolution.
    middle=C[2::4,2::4]
    colors=np.where((middle.sum(2)>0)[:,:,None],.53*middle+.47*colors,colors)
    colors+=np.clip(colors-sum(np.roll(colors,t,axis=k) for k in (0,1) for t in (-1,1))/4,-36,28)*.48
    pix=np.zeros((64,64,4),np.uint8)
    pix[:,:,:3]=np.clip(np.round((colors*1.02-13)/14)*14,[50,43,61],255)
    pix[:,:,3]=np.where(coverage[:,:,0]>.28,255,0)
    xx,yy,zz=iris
    u=int(32+xx*w.co-yy*w.si);v=int(48+(xx*w.si+yy*w.co)*.51-zz*.86)

    # Only emphasize a visible eye. In the receding view the skull can hide it.
    if frame<8 and pix[v,u,3] and angle>-.8:
        for dx,dy in [(0,1),(-1,0),(1,0),(0,-1)]:
            if pix[v+dy,u+dx,3]:
                pix[v+dy,u+dx,:3]=np.maximum([54,44,59],pix[v+dy,u+dx,:3]*.49)
        pix[v,u]=[255,216,101,255]
    y,x=np.indices((64,64))+.5
    u=x-32.7
    v=(y-48.4)*1.95
    rad=(4,4,5,6,7,4,6,11)[i]
    footprint=((w.co*u+w.si*v)/rad)**2+((w.si*u-w.co*v)/(rad*.46+1))**2
    sh=(footprint<1)&(pix[:,:,3]==0)
    pix[sh]=[45,48,66,92] if i!=3 else [138,185,217,130]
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
    sheet.save(w.OUT/f'bro_icefaun{slots[i]}.bmp')

if __name__=='__main__':
    for i in range(8):
        bake(i)
