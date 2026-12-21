// Frostbloom. Render each botanical form from the same seed in every pose.
const {createCanvas:C}=require('@napi-rs/canvas')
let seed;function r(){return (seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296}
const range=(a,b)=>a+(b-a)*r();
const pal=s=>s.split(' ').map(h=>'#'+h)
function tree(i,v,f,small=false){
seed=35853+i*27+v*3371
const S=4,c=C(96*S,88*S),g=c.getContext('2d')
g.scale(S,S);g.translate(30,68)
if(small)g.scale(.72,.65)
if(f>=8&&f<11){let z=[.32,.56,.78][f-8];g.scale(z,z)}
if(f>=11){let a=[.24,.62,1.05,Math.PI/2][f-11];g.scale(1,1-.38*Math.sin(a));g.rotate(a)}
const phase=f<8?f*Math.PI/4:0
const breath=(x,y)=>Math.sin(phase+x*.14+y*.11+v)-Math.sin(x*.14+y*.11+v)
const lean=[0,3,-2,1,-3,2][v]
const spread=[1,.94,1.04,.88,1,.97][v]
g.scale(spread,[1,1.09,.94,1.13,.91,1.03][v])
function egg(x,y,w,h,col,a=0){g.fillStyle=col;g.beginPath();g.ellipse(x,-y,w,h,-a,0,Math.PI*2);g.fill()}
function branch(pts,w,end=0,p=bark,shade=0){
let l=pts.length/2-1;
for(let j=0;j<=l*12;j++){
let t=j/12,k=Math.min(l-1,Math.floor(t)),f=t-k;
let get=(n,axis)=>pts[Math.min(l,Math.max(0,n))*2+axis];
function interp(a){let A=get(k-1,a),B=get(k,a),D=get(k+1,a),E=get(k+2,a);return B+.5*f*(D-A+f*(2*A-5*B+4*D-E+f*(3*(B-D)+E-A)))}
let x=interp(0),y=interp(1),z=(w+(end-w)*t/l)*(.98+.07*Math.sin(j*.73))+.09;
let dx=get(k+1,0)-get(k,0),dy=get(k+1,1)-get(k,1),len=Math.hypot(dx,dy)||1;
let a=-dy/len,b=dx/len;if(a>b){a=-a;b=-b}
for(let [off,m,tone] of [[0,1,0],[.17,.81,1],[.37,.59,2],[.54,.35,3],[.65,.14,4]]){
egg(x+off*z*a,y+off*z*b,z*m,z*m,p[Math.min(5,Math.max(0,tone+shade+(r()<.12?1:0)))])}
}}
function bulb(x,y,w,h,p,rot=0){for(let [k,u,v] of [[0,1,0],[1,.9,.07],[2,.75,.19],[3,.54,.34],[4,.3,.49],[5,.13,.61]])egg(x-w*v*.62,y+h*v,w*u,h*u,p[k],rot)}
function twig(x,y,l,p){branch([x,y,x+l*.4,y+1,x+l,y+3],.65,0,p)}
function trunk(h,d,p=bark,w=3.5){
for(let j=0;j<7;j++){let a=j*.94;branch([0,5,Math.cos(a)*3,1,Math.cos(a)*range(5,9),Math.sin(a)*2],1.7,.05,p)}
branch([0,.6,-1,6,d*.46,12,d,h],w,1.4,p)
for(let j=-2;j<3;j++)branch([j*1.6,0,j-1,5,d*.46+j*.8,11,d+j*.55,h-1],.6,.18,p,j<0?1:0)
}
const bark=pal('473744 64505a 855f60 a97e72 cfa886 e8cab0'),fir=pal('323c4d 3e5164 536f7e 749595 aac1bb d3ddd8'),berry=pal('57374e 743d5b a44a67 c86680 eb9d99 f9d4bf'),blue=pal('403856 584769 785981 997299 b991ae ddbace'),gold=pal('5f3b4b 8b4850 b35a4d d78253 eeb671 f9db9a'),snow=pal('697698 8697af acbdd5 d0dfeb e0eef7 f4fbff'),pale=pal('564357 776475 937b86 b19a9e cab9ad e2d4bf')
const R=range,B=branch,E=egg,U=bulb
function cap(x,y,w,a=0){for(let j=0;j<w*1.6;j++){let d=R(-w,w),h=y+a*d+.25*breath(x+d,y)+.6*(1-d*d/w/w)+R(-.44,.44);E(x+d,h,1.3,.87,snow[2],a);E(x+d-.2,h+.43,1.1,.64,snow[3+~~(r()*3)],a)}}
function plume(x,y,w,h,p,t=0){for(let k=0;k<w*h*2.7;k++){let d=R(-1,1),v=R(-1,1);if(d*d+v*v>1)continue;let X=x+w*d,Y=y+h*v+t*d*w;Y+=.51*breath(X,Y)*(.3+.7*Math.abs(d));E(X,Y,R(.56,1.69),R(.46,1),p[Math.min(5,Math.max(0,~~(2+v*1.9+r()*2-d*.84)))],R(-.7,.7));if(v>.44&&r()<.59)E(X,Y+.36,1,.62,snow[~~R(2,6)],t)}}
function berryDrop(x,y,n,p=berry){for(let j=0;j<n;j++){let X=x+R(-2,2),Y=y-R(2,7)+.62*breath(X,y);X+=.42*breath(X,y+8);B([x,y,X,Y],.39,.14,bark);U(X,Y,R(.84,1.6),R(1.42,2.4),p)}}
// I. Cloud cedar. Each fork carries a flat, snowy pad.
if(i===8){
trunk(20,-4+lean,pale)
const forks=[
[[-17,25],[13,24],[-8,33],[5,32],[1,23]],
[[-15,22],[16,28],[-7,31],[4,37],[0,26]],
[[-16,29],[14,20],[-6,35],[9,32],[1,24]],
[[-15,26],[14,27],[1,37],[-2,19]],
[[-16,21],[14,24],[-11,34],[3,36],[1,27],[11,31]],
[[-17,23],[16,25],[-7,31],[7,35],[1,19]]]
for(let [x,y] of forks[v]){
B([-2,11,x*.44+lean*.4,y-3,x,y],2,.48,bark)
plume(x,y,8.5,3.5,fir);cap(x-1,y+2.6,5);if(x<1)berryDrop(x,y-2,3)
}}
// E. Shelf colony. Move only the spores hanging beneath the shelves.
if(i===4){
trunk(32,2+lean,bark,3.8)
for(let [X,Y,w] of [[2,37,8],[-7,29,11],[9,24,10],[-5,17,7],[4,11,5]]){
let x=v?(v%2?-X:X)+R(-2,2)+lean*.55:X,y=v?Y+R(-2,2):Y
B([1,y-7,x,y-3,x,y],2,2,bark)
for(let k=0;k<6;k++)E(x-k*.37,y+.74*k,w*(1-k*k/39),w*.34*(1-k*k/39),[blue[0],berry[3],berry[1],blue[3],snow[2],snow[4]][k],x*.014)
cap(x-1,y+4,w*.71,x*.014);berryDrop(x,y-2,2,gold)
}}
// K. Rose larch.
if(i===10){
const d=-3+lean*1.6
trunk(42,d,pale,2.4)
let j=0
for(let y=42;y>10;y-=[3.4,4,3.15,3.75,4.35,3.55][v]){
let x=d*y/42,s=(j++ + v)%2?1:-1,t=x+s*R(4,11)
B([x,y-3,t,y,t+s*2,y+5],1.24,.15,pale);plume(t,y+1,4,5,berry,.42*s);cap(t,y+4,2)
}}
// N. Crown spider. Each frond moves at its tip.
if(i===13){
trunk(20,-3+lean,bark)
for(let j=0;j<20;j++){
let x=R(-18,17)+lean,y=R(30,40)-Math.abs(x)*.25
let tip=R(8,18)
B([-2+lean*.62,16,x*.65,y,x,y-5,x*1.14+.93*breath(x,tip),tip+.66*breath(x+6,tip)],R(1.7,3.52),0,j%3?blue:fir)
cap(x*.65,y,R(1,4))}
plume(-1+lean,37,5,5,berry)
}
// R. Blueberry oak.
if(i===17){
trunk(19,1+lean,bark,4.2)
for(let [X,Y] of [[-12,23],[12,22],[-7,31],[6,31],[0,21]]){
let x=v?X+R(-2,2)+lean*.62:X,y=v?Y+R(-3.5,3.5):Y
B([1,10,x*.51,y-7,x,y],2,.45,bark);plume(x,y,9,7,fir);cap(x,y+5,6)
for(let j=0;j<5;j++)U(x+R(-6,6),y+R(-4,1),1.55,1.75,berry)
}}

for(let side of [-1,1])cap(side*4,1,1.7)
return finish(c)
}
function finish(big){
const out=C(96,88),o=out.getContext('2d');o.imageSmoothingQuality='high';o.drawImage(big,0,0,96,88);
let z=o.getImageData(0,0,96,88),D=z.data
for(let k=0;k<D.length;k+=4){
let a=D[k+3];if(a<55){D.fill(0,k,k+4);continue}
D[k+3]=a<145?170:255
let n=((k/4*157+(k/4%96)*Math.floor(k/384)*31)%25)-12+((D[k]*.4+D[k+1]*.6)-102)*.12+1
for(let j=0;j<3;j++)D[k+j]=Math.round((D[k+j]+n)/6)*6
}
o.putImageData(z,0,0);return out
}
const quarry=require('./frost_quarry.cjs')
function objects(){
let seed,g,p=pal('382443 5d315e 894875 b56a96 d898af fff4fa'),h=pal('57264b a13b69 d85484 f78996 ffc49e fff2cc'),b=pal('887fa1 c6cae1 edf5ff e9d1ff cfe5ff fffaff')
const rand=()=> (seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296,R=(a,b)=>a+rand()*(b-a)
function poly(col,...pts){g.fillStyle=col;g.beginPath();for(let [x,y] of pts)g.lineTo(x,y);g.closePath();g.fill()}
function e(x,y,w,d,col,a=0){g.fillStyle=col;g.beginPath();g.ellipse(x,y,w,d,a,0,7);g.fill()}
function rod(x,y,u,v,r,t,col,bend=0){let a=Math.atan2(v-y,u-x),l=Math.hypot(u-x,v-y);g.save();g.translate(x,y);g.rotate(a);g.fillStyle=col;g.beginPath();g.moveTo(0,r);g.quadraticCurveTo(l*.48,bend+r,l,t);g.lineTo(l,-t);g.quadraticCurveTo(l*.48,bend-r,0,-r);g.fill();g.restore()}
function rib(x,y,u,v,r,t,curve,P=p){
 rod(x,y,u,v,r,t,P[0],curve);rod(x-.14*r,y+.21*r,u-.18*t,v+.18*t,r*.74,t*.7,P[2],curve)
 rod(x-.41*r,y+.54*r,u-.45*t,v+.23*t,r*.27,t*.32,P[4],curve)
}
function snow(x,y,w,a=0){
 g.save();g.translate(x,y);g.rotate(a)
 e(0,0,w,.8+w*.19,b[0]);e(-.16,.65,w*.97,.65+w*.15,b[1])
 for(let i=0;i<5;i++){let f=i/2-1;e(f*w*.77,1+(1-f*f)*w*.15,w*.28,.47+R(.23,.94),b[i===4?1:2])}
 g.restore()
}
function gem(x,y,r,z,P=h){
 e(x,y,r,z,P[0]);e(x-r*.08,y+z*.13,r*.8,z*.78,P[2]);e(x-r*.23,y+z*.34,r*.52,z*.48,P[4]);e(x-r*.28,y+z*.59,r*.27,z*.2,P[5])
}
function base(){
 for(let k=0;k<8;k++){let x=R(-8,8),y=R(-2,1);rib(0,6,x,y,1.3,.32,R(-2,2));if(k%2===0)snow(x*.73,y+1,1.35)}
}
function bract(x,y,w,d,a){
 g.save();g.translate(x,y);g.rotate(a)
 e(0,0,w,d,p[0])
 for(let k=-4;k<=4;k++){let t=k/4;rod(t*w*.91,-d*Math.sqrt(1-t*t)*.95,t*w*.67,d*.59,.78,.28,p[2+(k%2===0?1:0)],-t*.63)}
 e(-w*.1,d*.46,w*.96,d*.61,p[3])
 snow(-.2,d*.83,w*.86)
 g.restore()
}
function obj(id){
 seed=42831+id
 if(id===531){
 p=pal('473744 64505a 855f60 a97e72 cfa886 e8cab0')
 base();rib(0,1,-.65,5,4,3.2,0);e(-.65,5,3.6,1.67,p[0]);e(-.8,5.25,3,1.27,p[4]);e(-.65,5.25,1.64,.72,p[2]);snow(-3,4,1.87);snow(4,1,1.6);p=pal('382443 5d315e 894875 b56a96 d898af fff4fa');return}
 const pine=pal('364456 44566a 517681 78999e a9c9cc e8f2f6')
 const bark=pal('43384c 594757 775960 957674 be9986 e6cdb9')
 const rose=pal('633b54 894964 b9516c d97b87 f5a99e fff1d7')
 const wheat=pal('604755 895d59 b98067 d49772 f4ce97 fff1d2')
 function chip(x,y,w,z){
  poly('#554e62',[x-w,y],[x-w*.6,y+z*.8],[x+w*.31,y+z],[x+w,y+1],[x+w*.6,y-1],[x-w*.43,y-1])
  poly('#857689',[x-w,y],[x-w*.6,y+z*.8],[x+w*.31,y+z],[x,y+.2])
  rod(x-w*.64,y+z*.74,x+w*.34,y+z,.59,.35,'#b5ced5')
  if(z>3)snow(x-w*.16,y+z*.86,w*.59,.12)
 }
 function tuft(x,y,w,z,type){
  for(let k=-4;k<=4;k++){
   let t=k/4,u=x+w*t,v=y+z*(1-.64*t*t)*R(.69,1.1)
   rib(x+t*2,y,u,v,1.28,.16,t*1.6,pine)
   if(type&&k%2===0)gem(u,v,1.39,1.6,type)
  }
  if(w>5)snow(x-1,y+1,w*.38)
 }
 function snag(x,height,dir){
  rib(x,0,x+dir*4,height,3.3,.77,dir*2,bark)
  for(let j=0;j<7;j++){
   let s=j%2?1:-1,y=height*(.25+j*.09),u=x+s*R(6,13)+dir*2
   rib(x+dir*y/height*3,y,u,y+5,1.35,.31,-2*s,bark)
   rib(u-s*3,y+1.6,u-s*4,y+R(6,10),.94,.18,s,bark)
   if(j%3!==0)snow(u-s*4,y+3,2.38,s*.32)
  }
  tuft(x,0,6,4)
 }
 if(id>=532&&id<=541){
  const stage=(id-532)%5,heads=id<537?rose:wheat
  seed=id<537?161:234
  // A circular plot in map space projects to an ellipse. Keep roots fixed through harvest.
  const roots=Array.from({length:138},(_,k)=>{
   const r=Math.sqrt((k+.5)/138),a=k*2.39996323
   return [20*r*Math.cos(a)+R(-.44,.44),9*r*Math.sin(a)+R(-.41,.41)]
  }).sort((a,b)=>b[1]-a[1])
  for(const [x,y] of roots){
   let u=x+R(-1.6,1.6),z=y+R(1.7,4.2)+stage*2.55
   e(x,y,1.76,1.02,pine[1])
   if(stage===4){rod(x-1,y,x+1,y+1,.75,.34,bark[4]);continue}
   rod(x,y,u,z,1,.34,pine[2])
   rod(x,y,u-1.6,y+(z-y)*.77,.82,.22,pine[4],-.71)
   rod(x,y,u+1.6,y+(z-y)*.62,.76,.14,pine[3],.65)
   if(stage>=2)gem(u,z,stage===3?1.32:.79,stage===3?2.16:1.04,heads)
  }
  return
 }
 if(id===20||id===22||id===506){snag(0,id===22?33:id===506?28:22,id===20?-1:1);return}
 if(id===505){
  rib(-12,-1,14,8,2.91,1.52,-.72,bark);rib(-4,1,-7,8,1.5,.4,1,bark)
  snow(4,7,6,.37);tuft(-8,0,6,4);return
 }
 if([500,503,504,511,543,550,553,554,555].includes(id)){
  let n=id===511?7:id%3+2
  for(let i=0;i<n;i++)chip(R(-8,8),R(-2,2),R(2,5),R(1.6,id===511?9:id===504?6:3.9))
  if(id===503||id===554)tuft(3,-1,4,5)
  return
 }
 if([507,508,512,513,559].includes(id)){
  let n=id===512?4:id===507?3:2
  for(let j=0;j<n;j++){
   let x=(j-(n-1)*.5)*6,z=R(5,9)+j*(id===512?6:3)
   rib(x,0,x-1,z,1.84,.93,1,bark)
   for(let i=0;i<2;i++)bract(x-1+i*2,z-i*4,4.48-i,1.9,.13-i*.36)
  }
  tuft(0,0,7,4);return
 }
 if([514,515,542,544,545,556,557].includes(id)){
  for(let k=0;k<4;k++)tuft(R(-8,8),R(-2,2),R(4,7),R(5,id===514?17:10),k===2&&id%2?rose:null)
  return
 }
 tuft(0,0,id===546?5:7,id===546?11:4+id%5,[501,509,552].includes(id)?rose:id===558?pine:null)
}
return function(i){
 if(i>=516&&i<=527)return quarry(i)
 let big=C(96*3,88*3);g=big.getContext('2d');g.scale(3,-3);g.translate(30,-68)
 obj(i)
 let c=C(96,88),q=c.getContext('2d');q.imageSmoothingQuality='high';q.drawImage(big,0,0,96,88)
 let im=q.getImageData(0,0,96,88),d=im.data
 for(let k=0;k<d.length;k+=4)if(d[k+3]){
 let x=k/4%96,y=Math.floor(k/384)
 let noise=((x*1627+y*413+x*y*71)%41)-20
 for(let m=0;m<3;m++)d[k+m]=Math.round(((d[k+m]-106)*(i===531?1.13:1.04)+106+noise*(i===531?.81:.54))/7)*7
 d[k+3]=d[k+3]<58?0:255
 }
 q.putImageData(im,0,0)
 return c
}

}
const atlas=C(2880,2552),ctx=atlas.getContext('2d')
function place(c,n){ctx.drawImage(c,n%30*96,Math.floor(n/30)*88)}
for(let v=0;v<6;v++){
const poses=[8,4,10,13,17,13].map((id,i)=>Array.from({length:15},(_,f)=>tree(id,v,f,i===5)))
for(let i=0;i<9;i++)for(let f=0;f<15;f++){
const a=poses[i>5?i-6:i]
if(f>0 && f<8)a[f].getContext("2d").putImageData(a[0].getContext("2d").getImageData(26,63,8,6),26,63)
place(a[f],(v?195+(v-1)*135:0)+i*15+f)
}}
let n=135
const obj=objects()
for(let id of [...Array.from({length:60},(_,j)=>500+j).filter(j=>![528,529,530,547,548,549].includes(j)),20,22])place(obj(id),n++)
process.stdout.write(atlas.toBuffer('image/png'))
