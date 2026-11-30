/* NFS workout analysis v1. Raw data is immutable. Estimates are antenna/sensor motion, not validated whole-body COM. */
(function(root){
'use strict';
const finite=Number.isFinite,clamp=(x,a,b)=>Math.max(a,Math.min(b,x));
function parse(buffer){
 const u=new Uint8Array(buffer),v=new DataView(buffer);if(u.length<12||String.fromCharCode(...u.slice(0,8))!=='NFSRAW1\n')throw Error('Not a NeedForSpeed raw recording');
 const n=v.getUint32(8,true);if(n>20000||12+n>u.length)throw Error('Invalid recording header');
 const meta=JSON.parse(new TextDecoder().decode(u.slice(12,12+n))),counts=[meta.imuCount,meta.gpsCount,meta.clockCount,meta.eventCount];
 if(meta.format!==1||counts.some(x=>!Number.isSafeInteger(x)||x<0)||counts[0]>175000||counts[1]>2000||counts[2]>2000||counts[3]>128)throw Error('Unsupported recording layout');
 let at=12+n;const expected=at+counts[0]*20+counts[1]*104+counts[2]*20+counts[3]*16;if(expected!==u.length)throw Error('Incomplete recording: retry saving before replacing it');
 const uint64=o=>v.getUint32(o,true)+v.getUint32(o+4,true)*4294967296;
 const imu=[],gps=[],clocks=[],events=[];
 for(let i=0;i<counts[0];i++,at+=20){const tag=v.getUint8(at+12),kind=tag>>3;imu.push({host:uint64(at),seq:v.getUint32(at+8,true),tag,kind,slot:(tag>>1)&3,ticks:kind===4?v.getUint32(at+13,true):null,x:v.getInt16(at+13,true),y:v.getInt16(at+15,true),z:v.getInt16(at+17,true)});}
 for(let i=0;i<counts[1];i++,at+=104){const p=at+8,flags=v.getUint8(p+21),fix=v.getUint8(p+20);gps.push({host:uint64(at),tow:v.getUint32(p,true),valid:!!(flags&1)&&(fix===2||fix===3),fix,sats:v.getUint8(p+23),north:v.getInt32(p+48,true)/1000,east:v.getInt32(p+52,true)/1000,down:v.getInt32(p+56,true)/1000,speed:v.getInt32(p+60,true)/1000,sacc:v.getUint32(p+68,true)/1000,heading:v.getInt32(p+64,true)/1e5,headAcc:v.getUint32(p+72,true)/1e5,lat:v.getInt32(p+28,true)/1e7,lon:v.getInt32(p+24,true)/1e7,hacc:v.getUint32(p+40,true)/1000,backlog:v.getUint32(at+100,true)});}
 for(let i=0;i<counts[2];i++,at+=20)clocks.push({before:uint64(at),after:uint64(at+8),ticks:v.getUint32(at+16,true)});
 for(let i=0;i<counts[3];i++,at+=16)events.push({host:uint64(at),code:v.getUint32(at+8,true),value:v.getUint32(at+12,true)});
 return {meta,imu,gps,clocks,events,bytes:u.length};
}
function median(a){if(!a.length)return NaN;const s=a.slice().sort((a,b)=>a-b),i=s.length>>1;return s.length%2?s[i]:(s[i-1]+s[i])/2;}
function clockFit(clocks){
 const good=clocks.filter(x=>x.after>=x.before&&x.after-x.before<2000);if(good.length<3)return null;
 // Unwrap the 32-bit sensor counter; use a centered least-squares fit to all bounded reads.
 let tick=good[0].ticks,last=good[0].ticks;const p=good.map((r,i)=>{if(i){tick+=(r.ticks-last)>>>0;last=r.ticks;}return[tick,(r.before+r.after)/2];});
 const mx=p.reduce((s,x)=>s+x[0],0)/p.length,my=p.reduce((s,x)=>s+x[1],0)/p.length;
 let xx=0,xy=0;for(const [x,y] of p){xx+=(x-mx)**2;xy+=(x-mx)*(y-my);}const scale=xy/xx;if(!finite(scale)||scale<19||scale>24)return null;
 return {scale,offset:my-scale*mx,originTick:p[0][0],originHost:p[0][1],residualUs:Math.sqrt(p.reduce((s,[x,y])=>s+(y-(my+scale*(x-mx)))**2,0)/p.length)};
}
function timedImu(data){
 const fit=clockFit(data.clocks);if(!fit)return {samples:[],fit:null};let tick=null,lastRaw=null,slot=null;const samples=[];
 for(const r of data.imu){if(r.kind===4){if(lastRaw===null){tick=r.ticks;const k=Math.round((fit.originTick-tick)/4294967296);tick+=k*4294967296;}else tick+=(r.ticks-lastRaw)>>>0;lastRaw=r.ticks;slot=r.slot;continue;}
  if(r.kind!==1&&r.kind!==2)continue;
  // Timestamp must match this time slot. Do not infer across missing FIFO timestamp records.
  if(tick===null||slot!==r.slot)continue;const host=fit.offset+tick*fit.scale;
  samples.push({...r,t:(host-data.meta.startHostUs)/1e6,x:r.x*(r.kind===2?.000488:.070),y:r.y*(r.kind===2?.000488:.070),z:r.z*(r.kind===2?.000488:.070)});
 }
 return {samples,fit};
}
function motionOnset(samples,gnssOnset){
 const a=samples.filter(x=>x.kind===2&&x.t>=.1&&x.t<=2),g=samples.filter(x=>x.kind===1&&x.t>=.1&&x.t<=2);
 if(a.length<300||g.length<300||gnssOnset<2.1)return {time:null,reason:'Need at least 2 seconds standing still before accelerating'};
 const norm=r=>Math.hypot(r.x,r.y,r.z),base=median(a.map(norm)),mx=median(a.map(r=>r.x)),my=median(a.map(r=>r.y)),mz=median(a.map(r=>r.z));
 const scatter=Math.sqrt(a.reduce((s,r)=>s+(r.x-mx)**2+(r.y-my)**2+(r.z-mz)**2,0)/a.length),spin=median(g.map(norm));
 if(base<.8||base>1.2||scatter>.035||spin>4)return {time:null,reason:'Initial IMU baseline was not still enough'};
 let first=null,last=null,found=null;for(const r of samples){if(r.kind!==2||r.t<Math.max(2,gnssOnset-.8)||r.t>gnssOnset+.25)continue;
  const moving=Math.hypot(r.x-mx,r.y-my,r.z-mz)>.075;
  if(moving){if(first===null||last===null||r.t-last>.03)first=r.t;last=r.t;if(r.t-first>=.06){found=first;break;}}else{first=null;last=null;}}
 return {time:found,reason:found===null?'No clear IMU motion onset near GNSS acceleration':'IMU movement onset; body movement and GNSS delay can shift timing',baselineG:base,scatterG:scatter};
}
// Per-axis [velocity, acceleration] Kalman filter, continuous white jerk, then RTS backward smoothing.
// Receiver sAcc is a heuristic noise scale, not an independent calibrated Gaussian bound.
function smoothAxis(points,key,jerk=12){
 if(!points.length)return [];const f=[],pred=[],cov=[],pcov=[];let x=[points[0][key],0],p=[1,0,0,100];
 for(let i=0;i<points.length;i++){
  const dt=i?points[i].t-points[i-1].t:0,q=jerk*jerk;
  const xp=[x[0]+dt*x[1],x[1]],pp=[p[0]+dt*(p[1]+p[2])+dt*dt*p[3]+q*dt**3/3,p[1]+dt*p[3]+q*dt*dt/2,p[2]+dt*p[3]+q*dt*dt/2,p[3]+q*dt];
  pred.push(xp.slice());pcov.push(pp.slice());const r=Math.max(.12,points[i].sacc)**2,S=pp[0]+r,k0=pp[0]/S,k1=pp[2]/S,e=points[i][key]-xp[0];
  x=[xp[0]+k0*e,xp[1]+k1*e];p=[pp[0]-k0*pp[0],pp[1]-k0*pp[1],pp[2]-k1*pp[0],pp[3]-k1*pp[1]];f.push(x.slice());cov.push(p.slice());
 }
 const out=f.map(x=>x.slice());for(let i=points.length-2;i>=0;i--){const dt=points[i+1].t-points[i].t,P=cov[i],R=pcov[i+1],det=R[0]*R[3]-R[1]*R[2];if(!(det>1e-15))continue;
  const b=[P[0]+dt*P[1],P[1],P[2]+dt*P[3],P[3]],C=[(b[0]*R[3]-b[1]*R[2])/det,(-b[0]*R[1]+b[1]*R[0])/det,(b[2]*R[3]-b[3]*R[2])/det,(-b[2]*R[1]+b[3]*R[0])/det],e=[out[i+1][0]-pred[i+1][0],out[i+1][1]-pred[i+1][1]];
  out[i]=[f[i][0]+C[0]*e[0]+C[1]*e[1],f[i][1]+C[2]*e[0]+C[3]*e[1]];
 }return out.map(x=>x[0]);
}
function integrate(points,start,target,key='estimated'){
 let distance=0,last=null;for(const p of points){if(p.t<start){last=p;continue;}if(!finite(p[key])){return {finish:null,distance,gap:true};}
  if(last&&finite(last[key])&&p.t-last.t>0&&p.t-last.t<=.30001){const a=Math.max(start,last.t),dt=p.t-a,u=(a-last.t)/(p.t-last.t),v0=Math.max(0,last[key]+u*(p[key]-last[key])),v1=Math.max(0,p[key]),d=(v0+v1)*dt/2;
   if(distance+d>=target&&target>0){const rem=target-distance,acc=(v1-v0)/dt,root=Math.sqrt(Math.max(0,v0*v0+2*acc*rem)),cross=v0+root>0?2*rem/(v0+root):dt;return {finish:a+clamp(cross,0,dt),distance:target};}distance+=d;
  }else if(last&&p.t-last.t>.30001)return {finish:null,distance,gap:true};last=p;
 }return {finish:null,distance};
}
function analyze(data,config={}){
 const cfg={kind:data.meta.capture?.repKind||'free',metres:data.meta.capture?.targetMetres||10,low:data.meta.capture?.targetLow||6,high:data.meta.capture?.targetHigh||7,...config};
 if(cfg.kind!=='fly'){cfg.low=null;cfg.high=null;}
 if(!['free','acceleration','fly'].includes(cfg.kind)||!finite(cfg.metres)||cfg.metres<1||cfg.metres>1000||(cfg.kind==='fly'&&(!finite(cfg.low)||!finite(cfg.high)||cfg.low<.5||cfg.high<cfg.low||cfg.high>20)))throw Error('Invalid rep settings');
 const warnings=[],points=[];let prev=null,elapsed=0;const gps=data.gps;
 for(const g of gps){if(prev!==null){const dt=(g.tow-prev+604800000)%604800000;if(dt===0)continue;if(dt>10000){warnings.push('GNSS epoch discontinuity');break;}elapsed+=dt/1000;}prev=g.tow;
  points.push({...g,t:elapsed,raw:Math.hypot(g.north,g.east),usable:g.valid&&g.sacc<=2&&g.speed>=0,estimated:null});
 }
 if(points.length<5)return {config:cfg,points,warnings:['Not enough GNSS samples for analysis'],result:null};
 // Host offset is a robust receipt/epoch alignment, not correction of unknown GNSS solution latency.
 const hostOffset=median(points.map(g=>(g.host-data.meta.startHostUs)/1e6-g.t));for(const p of points)p.t+=hostOffset;
 // Select a sustained fast, directionally coherent segment. Slow preparation and walk-back
 // headings must not establish the sprint axis; isolated peak-speed samples must not win.
 const moving=points.filter(p=>p.usable&&p.raw>2&&p.sacc<=.5);let directionPoints=[],best=-Infinity;
 for(let i=0;i<points.length;i++){
  let n=0,e=0,total=0;const window=[];
  for(let j=i;j<points.length&&points[j].t-points[i].t<=2.00001;j++){
   const p=points[j];if(!p.usable||p.raw<=2||p.sacc>.5||(j>i&&p.t-points[j-1].t>.30001))break;
   window.push(p);n+=p.north/p.raw;e+=p.east/p.raw;total+=p.raw;
  }
  if(window.length<12||window.at(-1).t-window[0].t<1.499)continue;
  const coherence=Math.hypot(n,e)/window.length,score=total/window.length;
  if(coherence>=Math.cos(15*Math.PI/180)&&score>best){best=score;directionPoints=window;}
 }
 if(!directionPoints.length&&moving.length>=3){const speeds=moving.map(p=>p.raw).sort((a,b)=>a-b),threshold=speeds[Math.floor((speeds.length-1)*.9)]*.75;directionPoints=moving.filter(p=>p.raw>=threshold);}
 let north=0,east=0;
 for(const p of directionPoints){const w=1/Math.max(.15,p.sacc)**2;north+=p.north*w;east+=p.east*w;}
 const length=Math.hypot(north,east),direction=length>0?[north/length,east/length]:null;
 if(!direction)warnings.push('No reliable running direction; forward analysis unavailable');
 const timed=timedImu(data),firstMoving=points.find(p=>p.usable&&p.raw>.8),onset=motionOnset(timed.samples,firstMoving?.t??0);
 const early=points.filter(p=>p.t<2&&p.usable);const rest=onset.time!==null&&early.length>=10&&median(early.map(p=>p.raw))<.35;
 let block=[];function flush(){if(!block.length)return;const n=smoothAxis(block,'north'),e=smoothAxis(block,'east');block.forEach((p,i)=>{const out=p._original||p;out.filteredNorth=n[i];out.filteredEast=e[i];out.estimated=direction?n[i]*direction[0]+e[i]*direction[1]:null;});block=[];}
 for(const p of points){if(!p.usable){flush();continue;}if(block.length&&p.t-block[block.length-1].t>.30001)flush();
  // Zero-velocity baseline is only used when both stationary IMU and low GNSS speed agree.
  if(rest&&p.t<Math.min(2,onset.time-.2))block.push({...p,north:0,east:0,sacc:.08,_original:p});else block.push(p);
 }
 flush();
 // Mark the confirmed initial stationary interval explicitly.
 if(rest)for(const p of points)if(p.usable&&p.t<Math.min(2,onset.time-.2))p.estimated=0;
 if(direction){for(const p of points)p.forwardRaw=p.usable?p.north*direction[0]+p.east*direction[1]:null;}
 const angles=directionPoints.map(p=>Math.acos(clamp((p.north*direction?.[0]+p.east*direction?.[1])/p.raw,-1,1))*180/Math.PI).filter(finite);
 const turn=angles.length?angles.filter(x=>x>20).length/angles.length:0;if(turn>.15)warnings.push('Direction changes substantially: split straight reps; a single forward axis is unsuitable');
 if(data.meta.capture?.fifoOverruns)warnings.push('IMU FIFO overrun: some stride data is missing');if(data.meta.capture?.clips)warnings.push('IMU clipped at full scale');if(!timed.fit)warnings.push('No reliable IMU clock alignment');
 if(points.some(p=>!p.usable))warnings.push('Unusable GNSS samples are left as gaps');
 if(points.filter(p=>p.usable&&p.sacc>.5).length>points.length*.1)warnings.push('Elevated GNSS speed uncertainty');
 let start=null,source='',result=null;
 if(cfg.kind==='acceleration'){
  // A sustained GNSS movement gate prevents interpreting a small stationary speed wiggle as a launch.
  let index=points.findIndex((p,i)=>finite(p.estimated)&&p.estimated>.8&&points[i+1]?.estimated>.8&&points[i+2]?.estimated>.8);
  if(index>=0){const p=points[index],a=points[Math.max(0,index-2)],slope=(p.estimated-a.estimated)/(p.t-a.t),extrap=slope>.5?p.t-p.estimated/slope:p.t;
   start=onset.time!==null?onset.time:clamp(extrap,Math.max(points[0].t,p.t-1),p.t);source=onset.time!==null?'IMU motion onset + GNSS confirmation':'GNSS onset extrapolation (lower timing confidence)';
  }else warnings.push('No sustained acceleration found');
  if(!rest)warnings.push(onset.reason+'; acceleration timing is provisional');
 }else if(cfg.kind==='fly'){
  let first=null,last=null;for(const p of points){if(finite(p.estimated)&&p.sacc<=.5&&p.estimated-p.sacc>=cfg.low){if(last===null||p.t-last>.30001)first=p.t;last=p.t;if(p.t-first>=.299){start=p.t;break;}}else{first=null;last=null;}}
  source='Post-processed direction-aware speed, confirmed for 0.3 s';if(start===null)warnings.push('No confirmed target-speed entry found');
 }
 if(start!==null&&direction&&turn<=.15){const end=integrate(points,start,cfg.metres);result={start,finish:end.finish,elapsed:end.finish===null?null:end.finish-start,distance:end.distance,source,complete:end.finish!==null,gap:!!end.gap};if(end.gap)warnings.push('GNSS gap interrupts rep integration');
  if(end.finish!==null){const repPoints=points.filter(p=>p.usable&&p.raw>2&&p.t>=start&&p.t<=end.finish),turning=repPoints.filter(p=>(p.north*direction[0]+p.east*direction[1])/p.raw<Math.cos(20*Math.PI/180)).length;if(repPoints.length&&turning/repPoints.length>.15){warnings.push('Rep changes direction: forward-distance result withheld');result=null;}else {result.average=cfg.metres/result.elapsed;const raw=integrate(points,start,cfg.metres,'forwardRaw');result.rawElapsed=raw.finish===null?null:raw.finish-start;result.methodDifference=result.rawElapsed===null?null:result.elapsed-result.rawElapsed;}}
 }
 return {version:2,config:cfg,points,directionDeg:direction?(Math.atan2(direction[1],direction[0])*180/Math.PI+360)%360:null,direction,clock:timed.fit,imuOnset:onset,restBaseline:rest,result,warnings:[...new Set(warnings)],imuSamples:timed.samples.length,note:'Experimental antenna-forward estimate. Timing includes unknown GNSS solution latency; IMU onset is body movement, not independently measured COM motion. No IMU velocity integration or stride correction is applied.'};
}
function rangeStats(points,lo,hi,key="estimated"){let distance=0,covered=0,peak=-Infinity,min=Infinity,last=null;for(const p of points){if(p.t>=lo&&p.t<=hi&&finite(p[key])){peak=Math.max(peak,p[key]);min=Math.min(min,p[key]);}if(last&&finite(p[key])&&finite(last[key])&&p.t-last.t<=.30001){const a=Math.max(lo,last.t),b=Math.min(hi,p.t);if(b>a){const f=t=>last[key]+(p[key]-last[key])*(t-last.t)/(p.t-last.t);distance+=(f(a)+f(b))*(b-a)/2;covered+=b-a;}}last=p;}return {distance,covered,average:covered?distance/covered:null,peak:finite(peak)?peak:null,min:finite(min)?min:null,gap:covered<hi-lo-.02};}
function smoothFit(points,key='estimated',windowSeconds=.8){
 const half=Math.max(.15,Math.min(1.5,windowSeconds/2)),out=points.map(p=>({t:p.t,value:null}));let block=[];
 function flush(){for(let i=0;i<block.length;i++){
  const center=block[i],terms=[0,0,0,0,0],rhs=[0,0,0];let count=0;
  for(let j=i;j>=0;j--){if(center.t-block[j].t>half)break;add(block[j]);}
  for(let j=i+1;j<block.length;j++){if(block[j].t-center.t>half)break;add(block[j]);}
  function add(p){const u=(p.t-center.t)/half,w=Math.pow(1-Math.pow(Math.abs(u),3),3);if(w<=1e-9)return;let power=1;for(let k=0;k<5;k++){terms[k]+=w*power;if(k<3)rhs[k]+=w*power*p[key];power*=u;}count++;}
  let value=center[key];if(count>=3){const m=[[terms[0],terms[1],terms[2],rhs[0]],[terms[1],terms[2],terms[3],rhs[1]],[terms[2],terms[3],terms[4],rhs[2]]];let ok=true;
   for(let k=0;k<3;k++){let pivot=k;for(let j=k+1;j<3;j++)if(Math.abs(m[j][k])>Math.abs(m[pivot][k]))pivot=j;[m[k],m[pivot]]=[m[pivot],m[k]];if(Math.abs(m[k][k])<1e-10){ok=false;break;}const d=m[k][k];for(let j=k;j<4;j++)m[k][j]/=d;for(let r=0;r<3;r++)if(r!==k){const f=m[r][k];for(let j=k;j<4;j++)m[r][j]-=f*m[k][j];}}
   if(ok)value=m[0][3];
  }
  out[center._index].value=key==='raw'?Math.max(0,value):value;
 }block=[];}
 points.forEach((p,i)=>{if(!p.usable||!finite(p[key])){flush();return;}if(block.length&&p.t-block.at(-1).t>.30001)flush();block.push({...p,_index:i});});flush();return out;
}
const api={parse,analyze,clockFit,timedImu,smoothAxis,integrate,rangeStats,smoothFit,median};if(typeof module!=='undefined'&&module.exports)module.exports=api;else root.NFSAnalysis=api;
})(typeof window==='undefined'?globalThis:window);
