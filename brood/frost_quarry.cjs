// Split granite. Bake the full rock once. Each mining step removes a
// connected section along the existing facets, preserving the visible pixels.
const {createCanvas:C} = require('@napi-rs/canvas')

function fullRock(){
const p='393447 534859 6d5f73 86758a a28b97 bdaaac e2cfcb'.split(' ').map(h=>'#'+h)
const ice='313448 424a61 52617a 637f91 87a4af a1c5cd e1edee'.split(' ').map(h=>'#'+h)
let seed=8328,r=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296),R=(a,b)=>a+(b-a)*r()
let big=C(320,320),g=big.getContext('2d')
g.scale(5,5);g.translate(30,54);g.scale(1,-1)
function poly(col,...pts){g.fillStyle=typeof col=='number'?p[col]:col;g.beginPath();for(let [x,y] of pts)g.lineTo(x,y);g.closePath();g.fill()}
function stroke(c,w,...pts){g.strokeStyle=typeof c=='number'?p[c]:c;g.lineWidth=w;g.beginPath();for(let [x,y] of pts)g.lineTo(x,y);g.stroke()}
function block(x,y,w,h,l=0,k=0){
g.save();g.translate(x,y);g.transform(w,0,l,h,0,0)
const a=[-1,.04],b=[-.88,R(.47,.79)],c=[R(-.68,-.18),1],d=[R(.08,.55),R(.84,1)],e=[.91,R(.42,.8)],f=[1,.08],u=[R(-.5,.1),.57],v=[R(.1,.45),.09],m=[-.26,-.08],q=[-.67,.22]
poly(0,a,b,c,d,e,f,v,m);poly(1,u,d,e,f,v);poly(2,u,v,m,q);poly(3,a,b,u,q);poly(4+k,b,c,d,u);poly(3+k,u,d,e);poly(2,e,f,[.54,.22]);poly(5+k,b,c,[u[0]-.06,u[1]+.09]);poly(4,a,b,q);poly(1,q,m,[u[0],.35]);poly(0,v,[.48,.5],[.4,.15])
if(h>8){poly(2,b,[-.5,.52],[-.62,.28]);poly(5,b,[-.66,.47],[-.72,.23]);poly(1,u,[-.18,.32],[-.3,.25]);poly(4,d,[.57,.62],e)}
g.restore()}
function rubble(n,w=20){for(let j=0;j<n;j++){let x=R(-w,w),y=R(-3.8,1)+.004*x*x;block(x,y,R(.7,3.8),R(.9,4.6),R(-1,1))}}
function dust(x,y,w,tilt=0,depth=1){
let snow=['#8894b0','#b6c4d9','#d5e0ed','#f0f7ff']
for(let k=0;k<4;k++){
for(let j=0;j<w*1.6;j++){
let d=R(-w,w)*(1-k*.086),u=x+d-.14*k,v=y+tilt*d+(.7-d*d/(w*w))*depth+.37*k
g.fillStyle=snow[k];g.beginPath();g.ellipse(u,v,R(.6,1.8),(.46+R(.27,.78))*depth,tilt,0,7);g.fill()
}}}
function prism(x,y,w,h,l,col){
const a=[x-w,y],b=[x+w,y+1],d=[x+l*.74-w*.78,y+h*.78],e=[x+l*.74+w*.71,y+h*.8],v=[x+l*.74-w*.19,y+h*.66],m=[x+l,y+h],n=[x-.25*w,y]
const q=col||p
poly(q[0],a,d,m,e,b);poly(q[2],a,d,v,n);poly(q[1],v,e,b,n);poly(q[3],a,d,[x+l*.7-w*.46,y+h*.72],[x-w*.68,y+1])
poly(q[5],d,m,v);poly(q[3],m,e,v);poly(q[4],v,e,[x+w*.64,y+h*.25])
poly(q[2],v,[x+w*.64,y+h*.25],n);stroke(q[6],.74,d,m,v,n);stroke(q[4],.7,v,e)
stroke(q[5],.67,[x-w*.6+l*.35,y+h*.38],[x-w*.64+l*.56,y+h*.58])
if(h>18){stroke(q[6],.76,[x+l*.34-w*.8,y+h*.4],[x+l*.41-w*.1,y+h*.48]);dust(d[0]+1,d[1]+.55,1.3,-.15,.66)}
}
function floe(x,y,w,h,lean=0){
block(x,y,w,h,lean)
dust(x+lean-w*.14,y+h*.9,w*.51,-.08,.96)
}
function split(path,c0,c1,c2){
stroke(c0,2.4,...path);stroke(c1,1.35,...path);stroke(c2,.6,...path.slice(1))
}
rubble(14)
block(-10,0,10,30,4);block(10,0,10,25,2);block(-5,2,8,33,-2)
poly(0,[-4,27],[0,23],[-2,16],[2,12],[0,6],[-6,9],[-8,19])
for(let v of [[-9,3,3,12,2],[-4,5,3,18,2],[3,4,3,13,3],[10,2,3,11,5]])prism(...v,ice)
floe(13,-1,8,10);floe(-14,-1,8,9);block(-2,-2,6,5)
dust(-7,33,6,.1,1.6);dust(11,24,5,-.06,1.34);
rubble(22,21)
for(let j=0;j<5;j++)dust(R(-19,18),R(-2.2,1.5),R(.8,2.1),R(-.26,.26),.64)

let im=C(64,64),o=im.getContext('2d');o.imageSmoothingQuality='high';o.drawImage(big,0,0,64,64)
let z=o.getImageData(0,0,64,64),D=z.data
for(let j=0;j<D.length;j+=4){if(D[j+3]<75){D[j+3]=0;continue}D[j+3]=D[j+3]<142?166:255;let n=R(-13,13)+(r()<.095?R(12,43):0);for(let k=0;k<3;k++)D[j+k]+=n}
o.putImageData(z,0,0);return im}


// Pixel boundaries in the approved 64 by 64 source. Walk the two
// snow caps, then the outer ledges, leaving the central blue seam last.
const cuts = [
    [[21,52],[24,49],[29,48],[31,45],[34,42],[36,38],[37,38],[37,45],[35,52],[39,55],[37,60],[22,60]],
    [[13,47],[16,43],[19,45],[22,40],[24,39],[26,37],[28,35],[29,36],[30,44],[31,43],[35,39],[37,37],[38,44],[40,51],[42,55],[40,60],[13,60]],
    [[5,60],[5,48],[11,44],[16,43],[19,45],[22,40],[25,39],[27,32],[29,30],[31,37],[33,40],[36,37],[38,42],[41,43],[44,40],[47,43],[50,51],[49,60]],
    [[5,60],[5,42],[12,37],[15,33],[19,31],[22,35],[25,36],[28,31],[30,28],[32,38],[36,38],[39,36],[42,34],[45,36],[49,35],[53,39],[55,60]],
    [[5,60],[5,42],[12,37],[15,33],[19,31],[22,35],[25,36],[28,31],[30,28],[32,35],[34,25],[53,25],[55,60]]
]
function inside(x,y,points){
    let hit=false
    for(let i=0,j=points.length-1;i<points.length;j=i++){
        const [u,v]=points[i], [a,b]=points[j]
        if((v>y)!=(b>y) && x<(a-u)*(y-v)/(b-v)+u) hit=!hit
    }
    return hit
}
const source=fullRock().getContext('2d').getImageData(0,0,64,64).data
module.exports=function quarry(id){
    const c=C(96,88),ctx=c.getContext('2d'),out=ctx.createImageData(96,88)
    const stage=(id-516)%6
    for(let y=0;y<64;y++)for(let x=0;x<64;x++){
        const offset=(y*64+x)*4
        if(!source[offset+3] || cuts.slice(stage).some(cut=>!inside(x+.5,y+.5,cut))) continue
        const dx=id<522?x:59-x
        out.data.set(source.subarray(offset,offset+4),((y+14)*96+dx)*4)
    }
    ctx.putImageData(out,0,0)
    return c
}
