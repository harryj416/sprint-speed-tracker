const assert=require('node:assert/strict'),A=require('../workout-core.js');
function dataset(fn,duration=12){const gps=[];for(let i=0;i<=duration*10;i++){const t=i/10,s=fn(t);gps.push({host:1e6+t*1e6,tow:100000+i*100,valid:true,sacc:.15,speed:s,north:s,east:0,down:0,heading:0});}return {meta:{startHostUs:1e6,capture:{repKind:'acceleration',targetMetres:10,targetLow:6,targetHigh:7}},imu:[],gps,clocks:[],events:[]};}
let d=dataset(t=>t<3?0:Math.min(8,(t-3)*3));let r=A.analyze(d);assert(r.result?.complete);assert(Math.abs(r.result.start-3)<.3,JSON.stringify(r.result));assert(Math.abs(r.result.elapsed-Math.sqrt(20/3))<.25,JSON.stringify(r.result));assert.equal(r.directionDeg,0);
let east=dataset(t=>t<3?0:Math.min(8,(t-3)*3));for(const p of east.gps){p.east=p.north;p.north=0;}let e=A.analyze(east);assert(Math.abs(e.directionDeg-90)<1e-5);assert(Math.abs(e.result.elapsed-r.result.elapsed)<1e-6);
let fly=A.analyze(d,{kind:'fly',metres:20,low:6,high:8});assert(fly.result.complete);assert(fly.result.start>5&&fly.result.start<5.6);assert(fly.result.elapsed>2.5);
let bad=dataset(t=>t<3?0:Math.min(8,(t-3)*3));for(const p of bad.gps)if(p.tow>=105000&&p.tow<=105500)p.valid=false;let gap=A.analyze(bad);assert(!gap.result?.complete);assert(gap.warnings.some(x=>x.includes('gap')));
let stopped=dataset(()=>.1);assert.equal(A.analyze(stopped).result,null);assert.equal(A.analyze(stopped).direction,null);
let raw=JSON.stringify(d.gps);A.analyze(d);assert.equal(JSON.stringify(d.gps),raw,'Raw GNSS must not be modified');
const points=[{t:0,estimated:0},{t:1,estimated:10}];assert.equal(A.integrate(points,0,5).finish,null); // gap must not be bridged
assert.throws(()=>A.parse(new ArrayBuffer(20)),/Not a Need/);
const wrap=A.clockFit([{before:0,after:10,ticks:0xffff0000},{before:100000,after:100010,ticks:(0xffff0000+4579)>>>0},{before:200000,after:200010,ticks:(0xffff0000+9158)>>>0}]);assert(wrap&&wrap.scale>21&&wrap.scale<23);
console.log('PASS acceleration/fly crossing, direction rotation, stationary rejection, gap rejection, immutable GNSS, timestamp clock fit');

assert.equal(A.analyze(d,{kind:'acceleration',low:NaN,high:NaN}).config.low,null);
assert.equal(A.analyze(d,{kind:'free',low:NaN,high:NaN}).config.high,null);
assert.throws(()=>A.analyze(d,{kind:'fly',low:NaN,high:NaN}),/Invalid/);
// Slow preparation in a different direction must not bias the later straight sprint.
const prep=dataset(t=>t<2?0:t<5?2.5:t<6?0:t<8?(t-6)*4:8,14);
for(const point of prep.gps)if(point.tow<106000){point.east=point.north;point.north=0;}
const fitted=A.analyze(prep,{kind:'fly',low:6,high:9,metres:20});
assert(Math.abs(fitted.directionDeg)<1e-6,JSON.stringify(fitted.directionDeg));assert(fitted.result.complete);
console.log('PASS fly-only zone validation and sustained sprint direction despite off-axis preparation');

// Local curve preserves real quadratic acceleration, reduces alternating noise, and never bridges missing data.
const q=Array.from({length:101},(_,i)=>({t:i/10,usable:true,estimated:2+i/10+(i/10)**2*.2,raw:2+i/10+(i/10)**2*.2}));
const original=JSON.stringify(q), curve=A.smoothFit(q,'estimated',.8);
curve.forEach((p,i)=>assert(Math.abs(p.value-q[i].estimated)<1e-8));
const noisy=q.map((p,i)=>({...p,estimated:p.estimated+(i%2?.5:-.5)}));
const denoised=A.smoothFit(noisy,'estimated',.8);
assert(denoised.slice(5,-5).reduce((s,p,i)=>s+(p.value-q[i+5].estimated)**2,0)<1);
assert.equal(JSON.stringify(q),original);
const missing=q.map(p=>({...p}));missing[50].usable=false;
assert.equal(A.smoothFit(missing)[50].value,null);
const split=[{t:0,usable:true,estimated:1},{t:.1,usable:true,estimated:1},{t:1,usable:true,estimated:9},{t:1.1,usable:true,estimated:9}];
assert.deepEqual(A.smoothFit(split).map(p=>p.value),[1,1,9,9]);
const interval=Array.from({length:21},(_,i)=>({t:i/10,estimated:i/10,raw:2*i/10}));
assert(Math.abs(A.rangeStats(interval,.25,1.75).distance-1.5)<1e-8);
assert(Math.abs(A.rangeStats(interval,.25,1.75,'raw').distance-3)<1e-8);
console.log('PASS smooth curve preserves acceleration, suppresses jitter, preserves gaps and originals; selectable distance integral');
