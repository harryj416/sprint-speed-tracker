const vm=require('node:vm'),fs=require('node:fs'),assert=require('node:assert/strict');
const code=fs.readFileSync(require('node:path').join(__dirname,'page.h'),'utf8').split('<script>')[1].split('</script>')[0];
const base={bootId:'a',mode:'raw',selectedSpeed:5,smoothedSpeed:4.9,fix:true,fresh:true,age:30,satellites:10,hdop:1,measuredHz:10,epochIntervalMs:100,speedAccuracy:.1,requestedHz:10,valid:20,bad:0,uptime:5,configuration:'OK',elapsedMs:0,distanceM:0,coveredMs:0,missingMs:0,runActive:false,runHasResult:false,limitedSamples:0,runMode:'raw'};
async function setup(data=base,fail=false){const nodes={},events={},scheduled=[];let stopped=false;const context={document:{hidden:false,addEventListener:(e,f)=>events[e]=f,getElementById:id=>nodes[id]??={textContent:'',value:({volume:'0.08',flyVolume:'0.08',soundMode:'chord',targetSpeed:'6',tolerance:'0.05'}[id]||''),style:{},open:false}},window:{addEventListener:()=>{}},fetch:async(path)=>{if(path==='/fly/trace')return {ok:true,json:async()=>({bootId:data.bootId,id:data.flyId,points:[[0,0],[100,5],[200,null],[300,6]]})};if(fail)throw Error();return {ok:true,json:async()=>data}},AbortSignal,setTimeout:()=>{},setInterval:()=>{},performance:{now:()=>1000},Date};context.window.AudioContext=class{constructor(){this.currentTime=1;this.state='running';this.sampleRate=8000}async resume(){}createBiquadFilter(){return{frequency:{},Q:{},connect:()=>{},disconnect:()=>{}}}createConvolver(){return{connect:()=>{},disconnect:()=>{}}}createBuffer(c,n){return{getChannelData:()=>new Float32Array(n)}}createPeriodicWave(){return{}}createStereoPanner(){return{pan:{},connect:()=>{},disconnect:()=>{}}}createGain(){return{gain:{value:0,cancelScheduledValues:()=>{},linearRampToValueAtTime:()=>{},setValueAtTime:v=>scheduled.push(v),setTargetAtTime:(v,t)=>scheduled.push([v,t])},connect:()=>{},disconnect:()=>{}}}createOscillator(){return{frequency:{setTargetAtTime:()=>{}},setPeriodicWave:()=>{},connect:()=>{},start:()=>{},stop:()=>{stopped=true},disconnect:()=>{}}}};vm.createContext(context);vm.runInContext(code,context);await new Promise(r=>setImmediate(r));return{nodes,context,events,scheduled,isStopped:()=>stopped};}

(async()=>{
 const fly={...base,flyId:1,flyState:'armed',flyLow:6,flyHigh:7,flyTarget:30,flyDistance:0,flyZoneStart:0,flyFinish:0,flyElapsed:0};
 const x=await setup(fly);assert(x.nodes.mode.disabled);assert(x.nodes.start.disabled);

 await x.nodes.flyAudio.onclick();
 x.context.render({...fly,flyStage:1});assert(x.scheduled.length>0);
 const first=x.scheduled.length;x.context.render({...fly,flyStage:1});assert.equal(x.scheduled.length,first);
 x.context.render({...fly,flyStage:3});assert(x.scheduled.length>first);
 const third=x.scheduled.length;x.context.render({...fly,flyStage:2});assert.equal(x.scheduled.length,third);
 x.context.render({...fly,flyState:'flying',flyZoneStart:1000,selectedSpeed:5});assert(x.nodes.flyStatus.textContent.includes('TOO SLOW'));
 x.context.render({...fly,flyState:'flying',flyZoneStart:1000,selectedSpeed:8});assert(x.nodes.flyStatus.textContent.includes('TOO FAST'));
 x.context.render({...fly,flyState:'flying',flyZoneStart:1000,selectedSpeed:6.5});assert(x.nodes.flyStatus.textContent.includes('IN ZONE'));
 x.context.render({...fly,flyState:'complete',flyZoneStart:1000,flyFinish:6000,flyDistance:30});assert(x.nodes.flyStatus.textContent.includes('5.00 s'));
 const before=x.scheduled.length;x.context.render({...fly,flyState:'complete',flyZoneStart:1000,flyFinish:6000,flyDistance:30});assert.equal(x.scheduled.length,before);
 x.context.document.hidden=true;x.events.visibilitychange();assert(x.nodes.flyAudioStatus.textContent.includes('paused'));
 x.context.unavailable('Disconnected');assert(x.nodes.flyStatus.textContent.includes('Disconnected'));
 console.log('PASS fly live states, distinct speed cues, event deduplication, background audio and disconnect');
})();
