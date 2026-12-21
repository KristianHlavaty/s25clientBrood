from pathlib import Path
import char_ground as g
import numpy as np
from PIL import Image,ImageDraw
x,y,noise,relief,N=g.x,g.y,g.noise,g.relief,g.N
out=g.OUT
def rgb(h):return np.array(list(bytes.fromhex(h)),float)
def clamp(z):return np.clip(z,0,1)
def mix(a,b,t):return a+(b-a)*clamp(t)[...,None]
def light(c,z):return c+z[...,None]*[1,.98,.92]
def c(a):return np.clip(a,0,255).astype('uint8')
def generate():
 g.rng=np.random.default_rng(6147)
 frost,land,deep,shade,ore,glint,ice,vein=map(rgb,'e1eaf2 a392a3 61556a 49475c bb5976 f3afb0 87abc2 748897'.split())
 grain=noise(N)
 grit=grain*7+relief(grain)*2.1+noise(185)*4
 swell=noise(9)*.46+noise(23)*.3+noise(65)*.18+grain*.061
 wind=noise(14)*.44+noise(43)*.23+noise(90)*.14
 u=x+noise(11)*5+noise(44)*1.4
 v=y+noise(14)*4+noise(58)*1.3
 ridge=np.sin((u+4*v)*np.pi/32+noise(34)*.65)
 d,block=g.cells(17,31,.49)
 f,chip=g.cells(33,59,.54)
 edge=np.exp(-d*1.35)
 fissure=np.exp(-f*1.6)
 pockets=clamp(.36+wind*.66)
 spore=clamp((noise(132)-1.2)*1.8)*pockets
 for i in range(14):
  if i<=6:
   cover=clamp([.26,.46,.41,.38,.48,.41,.96][i]+swell*.31+wind*.21+ridge*.054)
   ground=mix(land,deep,.16-wind*.22-swell*.2)
   ground=mix(ground,vein,clamp(.34-wind*.74)*[.87,.35,.46,.73,.6,.51,.28][i])
   field=mix(ground,frost,cover)
   fleck=noise(72)
   field=light(field,grit*(1.12-.33*cover)+(relief(ridge)*5-10*fissure)*(1-.67*cover)+fleck*3)
   field=mix(field,glint,spore*[.21,.17,.48,.09,.21,.77,.03][i])
   # A common snow line keeps transitions soft. Give each tundra its own ground cover.
   if i==1:
    field=light(field,5+8*clamp(ridge+.32)*clamp(.65+wind))
   elif i==2:
    lichen=clamp(.52-wind*.72+fleck*.31)
    field=mix(field,rgb('a26986'),lichen*.34)
    field=mix(field,glint,spore*.68)
   elif i==3:
    chips=clamp(.29-swell*.49-fleck*.32)
    field=mix(field,rgb('527782'),chips*.32)
    field=light(field,relief(np.minimum(f,1.3))*7-12*chips*fissure)
   elif i==4:
    gravel=clamp((fleck-.5)*1.6)*clamp(.56-wind*.54)
    field=mix(field,deep,gravel*.54)
    field=light(field,10*np.roll(gravel,-1,axis=0)-4+chip*13)
   if i==0:field=mix(field,deep,fissure*pockets*.52)
  elif i<=11:
   # The lee side of each broken slab stays dark under its snow shelf.
   height=block*9+chip*4+np.minimum(d,3)+np.minimum(f,1.6)
   slope=np.roll(height,2,axis=0)-height
   face=block*35+chip*25+relief(height)*3+grit*.83
   crown=clamp((swell*.39+wind*.21+block*.73+chip*.35+slope*.16+[.07,.14,.04,.09,.41][i-7])*1.9)
   rock=mix(shade,land,.39+wind*.28)
   rock=mix(rock,vein,clamp(.25-swell*.49+edge*.35))
   field=light(mix(rock,frost*.91,crown),face*(1-crown*.48)-edge*17)
   field=mix(field,ice,edge*pockets*.4)
   # Windblown snow softens the slabs without changing the granite palette.
   stria=np.sin((u*2-v)*np.pi/16+ridge*.87)
   drift=clamp((swell*.64+wind*.32+block*.19+[.085,.115,.065,.09,.38][i-7])*1.35)
   skin=relief(ridge)*8+ridge*6+relief(stria)*9+stria*5+grit*.9
   powder=light(mix(rock,frost*.9,drift),skin*(1-drift*.51))
   field=mix(field,powder,.38)
   # Granite, snow shelves, broken scree and narrow blue-grey seams.
   if i==7:
    field=light(field,block*16-4)
   elif i==8:
    shelf=clamp(.24+swell*.34+ridge*.16+slope*.08)
    field=mix(field,frost*.93,shelf*.39)
   elif i==9:
    field=light(field,chip*35-14*fissure+relief(np.minimum(f,1.8))*5)
    field=mix(field,rgb('785969'),clamp(.26-wind*.52)*.28)
   elif i==10:
    seam=clamp(.38-.46*stria-.26*wind)
    field=mix(field,rgb('688fa6'),seam*.37)
    field=light(field,relief(stria)*7+stria*4)
  else:
   field=mix(ice,frost,.31+.29*swell+.21*block+.08*ridge)
   fleck=noise(72)
   field=light(field,grit*.41+ridge*2+relief(np.minimum(d,2.4))*5)
   cracks=edge*(.13+.47*pockets)+fissure*pockets*.19
   field=mix(field,shade,cracks)
   field=mix(field,frost,np.roll(cracks,1,axis=0)*(.62 if i==12 else 1))
  im=Image.fromarray(c(field*.89))
  if i==5:
   q=ImageDraw.Draw(im)
   for cx,cy in g.rng.integers(7,505,(210,2)):
    for dx,dy in g.rng.integers(-4,5,(4,2)):
     a,b=cx+dx,cy+dy
     q.ellipse((a-1,b-1,a+1,b+1),fill=tuple(c(deep)))
     q.point((a,b),fill=tuple(c(ore)));q.point((a,b-1),fill=tuple(c(glint)))
  pixels=np.asarray(im,dtype=float)
  pixels-=np.maximum(pixels-151,0)*.21
  Image.fromarray(c(pixels)).save(out/f'frost{i}.bmp')

if __name__ == '__main__':
 generate()
