// Simple nominal 400 m stadium oval. Rigid fits preserve metre scale and handedness.
const TrackModel=(()=>{
 const radius=36.8,straight=(400-2*Math.PI*radius)/2,arc=Math.PI*radius;
 const wrap=s=>(s%400+400)%400;
 function point(s){s=wrap(s);if(s<straight)return {x:-straight/2+s,y:-radius,tx:1,ty:0};s-=straight;if(s<arc){const a=-Math.PI/2+s/radius;return {x:straight/2+radius*Math.cos(a),y:radius*Math.sin(a),tx:-Math.sin(a),ty:Math.cos(a)}}s-=arc;if(s<straight)return {x:straight/2-s,y:radius,tx:-1,ty:0};s-=straight;const a=Math.PI/2+s/radius;return {x:-straight/2+radius*Math.cos(a),y:radius*Math.sin(a),tx:-Math.sin(a),ty:Math.cos(a)}}
 function project(x,y){let s;if(x>straight/2)s=straight+radius*(Math.atan2(y,x-straight/2)+Math.PI/2);else if(x< -straight/2){let a=Math.atan2(y,x+straight/2);if(a<0)a+=2*Math.PI;s=2*straight+arc+radius*(a-Math.PI/2)}else s=y>=0?straight+arc+straight/2-x:x+straight/2;const p=point(s);return {...p,s:wrap(s),distance:Math.hypot(x-p.x,y-p.y)}}
 function fit(rows,origin,start=0,direction=1){
  const anchor=point(start),stride=Math.max(1,Math.ceil(rows.length/160)),samples=rows.filter((p,i)=>i%stride===0||i===rows.length-1).map(p=>({x:p.x-origin.x,y:p.y-origin.y,w:p.speed>.8?1:.15}));
  const moving=rows.filter(p=>p.valid!==false&&p.speed>.8).slice(0,5);let hx=moving.reduce((s,p)=>s+p.e,0),hy=moving.reduce((s,p)=>s+p.n,0),hlen=Math.hypot(hx,hy);
  if(hlen<.01){const p=rows.find(p=>Math.hypot(p.x-origin.x,p.y-origin.y)>1);hx=p?p.x-origin.x:1;hy=p?p.y-origin.y:0;hlen=Math.hypot(hx,hy)}hx/=hlen;hy/=hlen;
  const seed=Math.atan2(anchor.ty*direction,anchor.tx*direction)-Math.atan2(hy,hx);
  function transform(p,a){const c=Math.cos(a),s=Math.sin(a);return {x:anchor.x+c*(p.x-origin.x)-s*(p.y-origin.y),y:anchor.y+s*(p.x-origin.x)+c*(p.y-origin.y)}}
  function cost(a){const c=Math.cos(a),s=Math.sin(a);let sum=0,total=0;for(const p of samples){const d=project(anchor.x+c*p.x-s*p.y,anchor.y+s*p.x+c*p.y).distance;sum+=p.w*(d<=3?d*d:6*d-9);total+=p.w}const alignment=(c*hx-s*hy)*anchor.tx*direction+(s*hx+c*hy)*anchor.ty*direction;return sum/Math.max(.001,total)+9*(1-alignment)}
  let angle=seed,best=Infinity;for(let i=-180;i<180;i+=2){const a=seed+i*Math.PI/180,v=cost(a);if(v<best){best=v;angle=a}}
  for(const step of [1,.2,.04,.008]){let center=angle;for(let i=-5;i<=5;i++){const a=center+i*step*Math.PI/180,v=cost(a);if(v<best){best=v;angle=a}}}
  const aligned=rows.map(p=>({...p,...transform(p,angle)}));let sum=0,total=0;for(const p of aligned){const w=p.speed>.8?1:.15;sum+=w*project(p.x,p.y).distance**2;total+=w}
  return {angle,anchor,origin,start:wrap(start),direction,rms:Math.sqrt(sum/Math.max(.001,total)),aligned,transform:p=>transform(p,angle),headingAvailable:moving.length>0};
 }
 function progress(aligned,start,direction){let previous=wrap(start),distance=0;return aligned.map(p=>{const s=project(p.x,p.y).s;distance+=((s-previous+600)%400-200)*direction;previous=s;return {...p,trackMetres:distance}})}
 return {radius,straight,point,project,fit,progress,wrap};
})();
