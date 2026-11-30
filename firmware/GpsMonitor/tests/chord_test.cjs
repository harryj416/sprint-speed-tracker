const fs=require('fs'),vm=require('vm'),assert=require('assert/strict');
const text=fs.readFileSync(require('path').join(__dirname,'../page.h'),'utf8');
const code=text.slice(text.indexOf('const CHORD_TARGETS='),text.indexOf('let audio=null'))+'\nthis.frame=chordFrame;this.targets=CHORD_TARGETS;';
const c={};vm.createContext(c);vm.runInContext(code,c);
assert.equal(c.targets.length,30);
const counts={};c.targets.forEach(f=>counts[f]=(counts[f]||0)+1);assert.deepEqual(counts,{'37.5':3,'75':3,'150':4,'300':4,'600':3,'900':4,'1200':4,'1500':2,'1800':3});
const locked=c.frame(6,6,.05,4);
locked.forEach((f,i)=>assert(Math.abs(1200*Math.log2(f/c.targets[i]))<=2.501));
assert.deepEqual(c.frame(5.96,6,.05,4),locked);assert.deepEqual(c.frame(6.04,6,.05,4),locked);
assert.deepEqual(c.frame(6,6,.05,100),locked); // stable destination; no wandering there
for(const speed of [0,1,3,5,5.949999,5.95,6,6.05,6.050001,7,10,100])for(const f of c.frame(speed,6,.05,4))assert(Number.isFinite(f)&&f>=20&&f<=6000);
const below=c.frame(5.949999,6,.05,4),above=c.frame(6.050001,6,.05,4);locked.forEach((f,i)=>{assert(Math.abs(f-below[i])<.001);assert(Math.abs(f-above[i])<.001)});
assert(c.frame(7,6,.05,4).some((f,i)=>Math.abs(1200*Math.log2(f/locked[i]))>50));
assert.deepEqual(c.frame(6,6,.05,4),locked); // no path-dependent drift after overshoot
console.log('PASS: original pitch inventory, slight detuning, stable target band, continuous boundaries, bounded overshoot and reversible mapping.');
