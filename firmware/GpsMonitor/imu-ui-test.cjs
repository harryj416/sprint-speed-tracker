const vm=require('node:vm'),fs=require('node:fs'),assert=require('node:assert/strict');
const code=fs.readFileSync(require('node:path').join(__dirname,'page.h'),'utf8').split('<script>')[1].split('</script>')[0];
const base={bootId:'a',mode:'raw',selectedSpeed:5,smoothedSpeed:4.9,fix:true,fresh:true,age:30,satellites:10,hdop:1,measuredHz:10,epochIntervalMs:100,speedAccuracy:.1,requestedHz:10,valid:20,bad:0,uptime:5,configuration:'OK',elapsedMs:0,distanceM:0,coveredMs:0,missingMs:0,runActive:false,runHasResult:false,limitedSamples:0,runMode:'raw'};
async function setup(data=base,fail=false){const nodes={},events={},scheduled=[];let stopped=false;const context={document:{hidden:false,addEventListener:(e,f)=>events[e]=f,getElementById:id=>nodes[id]??={textContent:'',value:({volume:'0.08',soundMode:'chord',targetSpeed:'6',tolerance:'0.05'}[id]||''),style:{},open:false}},window:{addEventListener:()=>{}},fetch:async()=>{if(fail)throw Error();return {ok:true,json:async()=>data}},AbortSignal,setTimeout:()=>{},setInterval:()=>{},performance:{now:()=>1000},Date};context.window.AudioContext=class{constructor(){this.currentTime=1;this.state='running';this.sampleRate=8000}async resume(){}createBiquadFilter(){return{frequency:{},Q:{},connect:()=>{},disconnect:()=>{}}}createConvolver(){return{connect:()=>{},disconnect:()=>{}}}createBuffer(c,n){return{getChannelData:()=>new Float32Array(n)}}createPeriodicWave(){return{}}createStereoPanner(){return{pan:{},connect:()=>{},disconnect:()=>{}}}createGain(){return{gain:{value:0,cancelScheduledValues:()=>{},setValueAtTime:v=>scheduled.push(v),setTargetAtTime:(v,t)=>scheduled.push([v,t])},connect:()=>{}}}createOscillator(){return{frequency:{setTargetAtTime:()=>{}},setPeriodicWave:()=>{},connect:()=>{},start:()=>{},stop:()=>{stopped=true},disconnect:()=>{}}}};vm.createContext(context);vm.runInContext(code,context);await new Promise(r=>setImmediate(r));return{nodes,context,events,scheduled,isStopped:()=>stopped};}

(async()=>{
 let x=await setup({...base,imu:{fresh:true,identity:112,readHz:238.9,interrupts:1234,message:'Reading motion',accelG:[0.01,-0.02,1.003],gyroDps:[0.1,-0.2,0.3]}});
 assert(x.nodes.imuState.textContent.includes('LSM6DSV responding'));
 assert(x.nodes.imuAccel.textContent.includes('1.003'));
 assert(x.nodes.imuGyro.textContent.includes('-0.20'));
 x.context.unavailable('Disconnected');assert.equal(x.nodes.imuAccel.textContent,'Acceleration: —');
 x=await setup({...base,imu:{fresh:false,identity:0,readHz:0,interrupts:0,message:'No LSM6DSV reply',accelG:[null,null,null],gyroDps:[null,null,null]}});
 assert(x.nodes.imuState.textContent.includes('No LSM6DSV reply'));assert(!x.nodes.imuAccel.textContent.includes('0.000'));
 console.log('PASS IMU live values, absent-sensor state, disconnect clearing');
})();
