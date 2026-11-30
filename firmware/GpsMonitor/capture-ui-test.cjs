const vm=require('node:vm'),fs=require('node:fs'),assert=require('node:assert/strict');
const code=fs.readFileSync(require('node:path').join(__dirname,'page.h'),'utf8').split('<script>')[1].split('</script>')[0];
const base={bootId:'a',mode:'raw',selectedSpeed:5,smoothedSpeed:4.9,fix:true,fresh:true,age:30,satellites:10,hdop:1,measuredHz:10,epochIntervalMs:100,speedAccuracy:.1,requestedHz:10,valid:20,bad:0,uptime:5,configuration:'OK',elapsedMs:0,distanceM:0,coveredMs:0,missingMs:0,runActive:false,runHasResult:false,limitedSamples:0,runMode:'raw'};
async function setup(data=base,fail=false){const nodes={},events={},scheduled=[];let stopped=false;const context={document:{hidden:false,addEventListener:(e,f)=>events[e]=f,getElementById:id=>nodes[id]??={textContent:'',value:({volume:'0.08',soundMode:'chord',targetSpeed:'6',tolerance:'0.05'}[id]||''),style:{},open:false}},window:{addEventListener:()=>{},confirm:()=>false},fetch:async()=>{if(fail)throw Error();return {ok:true,json:async()=>data}},AbortSignal,setTimeout:()=>{},setInterval:()=>{},performance:{now:()=>1000},Date};context.window.AudioContext=class{constructor(){this.currentTime=1;this.state='running';this.sampleRate=8000}async resume(){}createBiquadFilter(){return{frequency:{},Q:{},connect:()=>{},disconnect:()=>{}}}createConvolver(){return{connect:()=>{},disconnect:()=>{}}}createBuffer(c,n){return{getChannelData:()=>new Float32Array(n)}}createPeriodicWave(){return{}}createStereoPanner(){return{pan:{},connect:()=>{},disconnect:()=>{}}}createGain(){return{gain:{value:0,cancelScheduledValues:()=>{},setValueAtTime:v=>scheduled.push(v),setTargetAtTime:(v,t)=>scheduled.push([v,t])},connect:()=>{}}}createOscillator(){return{frequency:{setTargetAtTime:()=>{}},setPeriodicWave:()=>{},connect:()=>{},start:()=>{},stop:()=>{stopped=true},disconnect:()=>{}}}};vm.createContext(context);vm.runInContext(code,context);await new Promise(r=>setImmediate(r));return{nodes,context,events,scheduled,isStopped:()=>stopped};}


(async()=>{
 const c={available:true,active:false,hasData:false,id:0,elapsedMs:0,accelSamples:0,gyroSamples:0,timestampSamples:0,gnssSamples:0,clockChecks:0,fifoOverruns:0,clips:0,unknownTags:0,lostMarkers:0,markerCount:0,bench:false,reason:'Ready'};
 const data={...base,imu:{fresh:true,identity:112,readHz:239,interrupts:20,message:'Reading',accelG:[0,0,1],gyroDps:[0,0,0]},capture:c};
 let x=await setup(data);assert.equal(x.nodes.captureStart.disabled,false);assert.equal(x.nodes.captureStop.disabled,true);
 x.context.render({...data,capture:{...c,active:true,hasData:true,id:1,elapsedMs:10000,accelSamples:2400,gyroSamples:2400,gnssSamples:100}});
 assert(x.nodes.captureState.textContent.includes('RECORDING'));assert(x.nodes.imuZero.disabled);assert(x.nodes.start.disabled);assert(x.nodes.demoToggle.disabled);assert.equal(x.nodes.captureStop.disabled,false);assert.equal(x.nodes.captureMark.disabled,false);
 let prevented=false;x.nodes.captureDownload.onclick({preventDefault:()=>{prevented=true}});assert(prevented);
 x.context.render({...data,capture:{...c,hasData:true,id:1,elapsedMs:20000,accelSamples:4800,gyroSamples:4800,gnssSamples:200,reason:'Stopped'}});
 assert(x.nodes.captureState.textContent.includes('saved in device memory'));assert.equal(x.nodes.captureStop.disabled,true);assert.equal(x.nodes.captureStart.disabled,false);
 // Declining replacement must leave the retained session alone.
 let calls=0;x.context.fetch=async()=>{calls++;throw Error('unexpected request')};await x.nodes.captureStart.onclick();assert.equal(calls,0);
 x.context.unavailable('Disconnected');assert(x.nodes.captureStart.disabled&&x.nodes.captureStop.disabled);assert(x.nodes.captureState.textContent.includes('may continue'));
 console.log('PASS capture controls, mutually exclusive tests, download guard, replacement confirmation, reconnect messaging');
})();
