#pragma once
const char PAGE[] PROGMEM=R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>NeedForSpeed GPS</title>
<style>body{font:17px system-ui;background:#101820;color:#eef4f8;margin:0;padding:24px;max-width:650px;margin:auto}h1{font-size:27px}h2{font-size:18px}#state{padding:18px;border-radius:12px;background:#354452;font-size:24px;font-weight:700}.grid{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin:18px 0}.card{background:#1b2a36;padding:18px;border-radius:12px}.value{display:block;font-size:30px;font-weight:700;margin-top:8px}p,small{color:#bdcbd6;line-height:1.5}a{display:inline-block;background:#b7f5c5;color:#102519;padding:12px 18px;border-radius:8px;text-decoration:none;margin:12px 0}pre{white-space:pre-wrap;overflow-wrap:anywhere;font:11px monospace;max-height:280px;overflow:auto}summary{padding:12px 0;cursor:pointer}button,select{font:inherit;padding:12px;border-radius:8px;border:0;margin:6px 6px 6px 0}button{background:#b7f5c5;color:#102519}button:disabled{opacity:.45}input{width:100%}.range-pair{position:relative;height:40px;margin:12px 0}.range-pair input{position:absolute;left:0;top:6px;margin:0;pointer-events:none;appearance:none;background:transparent;height:24px}.range-pair input::-webkit-slider-runnable-track{height:4px;background:transparent}.range-pair:before{content:"";position:absolute;left:0;right:0;top:16px;height:4px;background:#547dad}.range-pair input::-webkit-slider-thumb{appearance:none;width:24px;height:24px;background:#ffcf66;border:2px solid #101820;border-radius:50%;pointer-events:auto;margin-top:-10px}.range-pair input::-moz-range-thumb{width:24px;height:24px;background:#ffcf66;pointer-events:auto}.panel{background:#1b2a36;border-radius:12px;padding:16px;margin:16px 0}</style>
<h1>NeedForSpeed · GPS test</h1><div id="state" role="status">Connecting…</div><p id="help">Reading the receiver.</p>
<div class="panel"><label for="mode">Speed estimate</label> <select id="mode"><option value="raw">Raw GNSS</option><option value="smoothed">Smoothed GNSS</option><option value="responsive">Responsive · light smoothing</option></select><small style="display:block">Smoothing reduces abrupt changes but can delay real acceleration. No mode corrects chest motion to centre-of-mass speed.</small><p id="filterNote"></p></div>
<div class="panel" id="workoutPanel"><h2>Workout reps</h2><p>Record a straight rep, then calculate the result on this phone after Stop. Full raw motion and directional GNSS are saved for later analysis.</p>
<label for="workoutKind">Rep type</label><select id="workoutKind"><option value="acceleration">Standing-start acceleration</option><option value="fly">Fly sprint · live beeps + review</option><option value="free">Free recording</option></select>
<div id="workoutDistanceSettings"><label for="workoutMetres">Target distance · metres</label><input id="workoutMetres" type="number" min="1" max="1000" step="1" value="10"></div>
<div id="workoutFlySettings" hidden><div class="grid"><div><label for="workoutLow">Zone minimum · m/s</label><input id="workoutLow" type="number" min="0.5" max="20" step="0.1" value="6"></div><div><label for="workoutHigh">Zone maximum · m/s</label><input id="workoutHigh" type="number" min="0.5" max="20" step="0.1" value="7"></div></div>
<label for="workoutPeak">Estimated top speed · m/s (optional)</label><input id="workoutPeak" type="number" min="0.5" max="30" step="0.1" placeholder="Blank: zone minimum is 90% of top speed">
</div><div id="workoutAudioSettings"><button id="flyAudio">Preview / enable beeps</button><label for="flyVolume">Beep volume</label><input id="flyVolume" type="range" min="0" max="0.3" step="0.01" value="0.08">
<p id="flyAudioStatus">Start enables beeps. Keep Safari visible and unlocked for audio.</p></div><div id="workoutFlyCues" hidden><p id="flyStatus" role="status">Ready.</p>
<small>Three rising run-up beeps; fourth beep starts the fly. Low double beep: too slow. High triple beep: too fast. Rising finish signal: distance complete. Raw recording then stops and saves automatically. Fly entry requires 0.3 s above the minimum after subtracting reported speed uncertainty (at most 0.5 m/s).</small></div>
<button id="workoutStart" disabled>Start rep recording</button><button id="workoutStop" disabled>Stop &amp; save rep</button><button id="workoutSave" disabled>Save / retry transfer</button>
<p id="workoutLive" role="status"></p><p id="workoutState" role="status">Connecting to device…</p><p id="workoutMessage" role="status"></p>
<small id="workoutInstructions">For acceleration: stay still 3–5 seconds after Start, run past your distance, decelerate, then The live finish sound marks the estimated distance; saving follows automatically. Keep Safari visible for audio.</small>
<h2>Phone workout library</h2><select id="workoutSaved" aria-label="Saved reps"></select><p id="workoutStorage">Checking phone storage…</p>
<button id="workoutBackup" disabled>Download whole workout ZIP</button><button id="workoutRaw" disabled>Download raw file</button><button id="workoutCurve" disabled>Download analysed curve CSV</button><button id="workoutDelete" disabled>Delete selected rep</button>
<p><small>Phone library stays in this Safari browser on http://192.168.4.1. Browser clearing/private mode/storage eviction may remove it. Download a workout ZIP to Files as your backup. Reconnect to the ESP to reopen this page; saved reps are retained across ESP restarts.</small></p>
<div id="workoutPlotArea" hidden><h2 id="workoutResult">Rep result</h2><p id="workoutWarnings"></p>
<div id="workoutGraph" role="img" aria-label="Raw horizontal and estimated forward speed over recording time" style="width:100%;height:350px;background:#101820;border-radius:8px"></div>
<small>Grey: raw horizontal GNSS speed. Green: estimated forward antenna speed (Kalman + backward pass). Fly reps show target-zone bounds. TradingView: drag to pan, scroll or pinch to zoom, and move over or long-press a point for its crosshair. The range controls below also work.</small>
<p id="workoutPoint">Tap the curve to inspect a sample.</p><button id="workoutZoomIn">Zoom in</button><button id="workoutZoomOut">Zoom out</button><button id="workoutReset">Full recording</button><button id="workoutFocus">Focus rep</button>
<label for="workoutDistanceSource">Distance / trend source</label><select id="workoutDistanceSource"><option value="estimated">Estimated forward speed</option><option value="raw">Raw horizontal GNSS speed</option><option value="trend">Smooth best-fit curve</option></select>
<label><input id="workoutFit" type="checkbox" style="width:auto"> Show smooth best-fit curve</label><label for="workoutFitSource">Fit from</label><select id="workoutFitSource"><option value="estimated">Estimated forward speed</option><option value="raw">Raw horizontal GNSS speed</option></select><label for="workoutFitWindow">Smoothing window · seconds</label><input id="workoutFitWindow" type="range" min="0.3" max="2" step="0.1" value="0.8"><p id="workoutFitNote"></p>
<p>Drag A and B to measure distance between two times. Zoom and pan leave this selection unchanged.</p><div class="range-pair"><input id="workoutRangeStart" aria-label="Selection start A" type="range" step="0.01"><input id="workoutRangeEnd" aria-label="Selection end B" type="range" step="0.01"></div>
<button id="workoutSelectionFull">Select full recording</button><button id="workoutSelectionRep">Select timed rep</button><button id="workoutSelectionZoom">Zoom to A–B</button>
<div class="grid"><div><label for="workoutFrom">Range start · seconds</label><input id="workoutFrom" type="number" step="0.01"></div><div><label for="workoutTo">Range end · seconds</label><input id="workoutTo" type="number" step="0.01"></div></div><p id="workoutRange"></p><button id="workoutReanalyze">Reanalyse with settings above</button><details><summary>Estimation method and limits</summary><p id="workoutMethod"></p><small>GNSS input is about 10 Hz; drawing a curve does not create independent 100 Hz velocity measurements. The filter allows acceleration changes without a hard acceleration cap. It can still distort real within-stride variation. No stride-phase COM correction is claimed. Unknown GNSS latency affects IMU-assisted start timing; use a measured course / video for independent timing validation.</small></details></div></div>
<details class="panel"><summary>Advanced raw recording</summary><p>One continuous raw IMU + GNSS recording, up to 3 minutes. Record first; tune from the saved data afterward.</p>
<label for="captureNotes">Mount / session notes (optional)</label><input id="captureNotes" type="text" maxlength="120" placeholder="Sternum mount orientation, surface, shoes…">
<details><summary>Indoor bench recording</summary><label><input id="captureIndoor" type="checkbox" style="width:auto"> Allow recording without a GNSS fix (bench tests only)</label></details>
<button id="captureStart" disabled>Start recording</button><button id="captureStop" disabled>Stop recording</button>
<p id="captureState" role="status">Waiting for device.</p><p id="captureCounts"></p><p id="captureHealth"></p>
<label for="captureActivity">Optional activity marker</label><select id="captureActivity"><option value="3">Standing still</option><option value="4">Walking</option><option value="5">Steady running</option><option value="6">Acceleration</option><option value="7">Deceleration</option><option value="8">Turn</option><option value="9">Mount adjustment</option><option value="10">Other</option></select><button id="captureMark" disabled>Mark activity</button>
<p id="captureMessage" role="status"></p><a id="captureDownload" href="/capture/download">Download combined recording CSV</a>
<small style="display:block">Stop before downloading. Download to your phone BEFORE unplugging or switching power: this recording is held in memory. A new recording replaces the previous one after confirmation. Phone disconnection does not stop recording.</small>
<details><summary>Suggested first test</summary><p>Stay still for 10 seconds after Start. Walk for 15 seconds. Do a straight steady run for 15–20 seconds, then walk. Do 2–3 straight accelerations with walk-back recoveries. Finish with 10 seconds still, then Stop and Download. Use comfortable efforts for this first equipment test. Keep the mount fixed; mark any adjustment. The 3-minute limit stops automatically.</p><p>A side-on slow-motion video of one pass can help identify foot contacts independently. Keep the battery separate from the sensor plate so its movement does not pull on the IMU.</p></details></details>
<div class="panel"><h2>Motion sensor check</h2><p id="imuState">Waiting for sensor status.</p><p id="imuAccel">Acceleration X / Y / Z: —</p><p id="imuGyro">Rotation X / Y / Z: —</p><small>Acceleration includes gravity: a stationary sensor should measure about 1g in total. Rotation should be near zero when still. Gently tilt or rotate to check the axes. These readings are diagnostic and do not yet correct speed or record synchronized motion sessions.</small></div>
<div class="panel"><h2>IMU velocity &amp; sound test</h2><p>Hold completely still, tap Zero velocity, and stay still for one second. Then move the sensor gently.</p>
<button id="imuZero" disabled>Zero velocity</button><button id="imuTestStop" disabled>Stop test</button><button id="imuSound">Enable sound</button>
<strong class="value" id="imuSpeed">— m/s</strong><p id="imuVelocityAxes">Velocity X / Y / Z: —</p><p id="imuTestState">Press Zero while stationary.</p>
<label for="imuVolume">IMU tone volume</label><input id="imuVolume" type="range" min="0" max="0.3" step="0.01" value="0.08"><p id="imuSoundState">Sound off</p>
<small>Pitch rises with estimated 3D sensor speed, including vertical motion. Axes are in a fixed level frame set at zero, not north/east. Gravity is compensated using the initial stationary reading and subsequent gyro rotation. No GPS is needed. This experimental estimate drifts; use short movements and zero again between trials. Returning to rest does not automatically reset velocity. Keep Safari visible and unlocked for sound.</small></div>
<div class="panel"><h2>Chord Lock</h2><label for="soundMode">Sound</label><select id="soundMode"><option value="chord">Chord Lock · sliding ensemble</option><option value="simple">Simple speed tone</option></select><label for="targetSpeed">Target speed · m/s</label><input id="targetSpeed" type="number" min="0.5" max="15" step="0.1" value="6"><label for="tolerance">Target band · ±m/s</label><input id="tolerance" type="number" min="0" max="0.5" step="0.01" value="0.05"><button id="tone">Start sound</button><label for="volume">Tone volume</label><input id="volume" type="range" min="0" max="0.3" value="0.08" step="0.01"><small>Chord Lock resolves at your target and slides into dissonance above it. Uses the selected speed estimate. Target band is a sound setting, not a guarantee of GPS accuracy. Keep this page visible and the phone unlocked. Missing or unreliable data silences the tone.</small><p id="audioState">Tone off</p></div>
<div class="panel"><h2>Indoor sound demo</h2><button id="demoToggle">Enable demo</button><div id="demoControls" hidden><strong>SIMULATED SPEED · not GPS</strong><label for="demoSpeed">Test speed · m/s</label><input id="demoSpeed" type="range" min="0" max="20" step="0.01" value="0"><p id="demoValue">0.00 m/s</p><button id="demoSweep">Run demo sweep</button><button id="demoPause">Stop sweep</button><small>Set your target above, tap Start sound, then move the slider or run the sweep. The sweep accelerates, holds target, overshoots, and returns. No simulated distance is recorded.</small></div><p id="demoMessage"></p></div>
<div class="panel"><button id="start" disabled>Start timer</button><button id="stop" disabled>Stop timer</button><p id="timer">0.0 s · 0.00 m</p><p id="coverage">Distance is an estimate, not a measured course length.</p><small>The selected mode is locked during a timed run. Start again to replace the result. Save the GPS log to keep the current summary before unplugging.</small><p id="actionMessage" role="status"></p></div>
<div class="grid"><div class="card">Speed · m/s<strong class="value" id="speed">—</strong><small id="kmh">— km/h</small></div><div class="card">Satellites used<strong class="value" id="sats">—</strong></div><div class="card">HDOP<strong class="value" id="hdop">—</strong><small>Lower is better; not an accuracy in metres.</small></div><div class="card">Age of speed sample<strong class="value" id="age">—</strong></div></div>
<div class="grid"><div class="card">Measured GNSS rate<strong class="value" id="rate">—</strong><small id="interval">Waiting for distinct measurement timestamps.</small></div><div class="card">Speed uncertainty estimate<strong class="value" id="accuracy">—</strong><small>Receiver estimate in m/s; not a guaranteed error bound.</small></div></div><p id="configuration"></p><p id="counts"></p><small>Display requests updates every 100 ms while open. GNSS rate above counts distinct measurements, not screen refreshes. Speed is antenna ground speed, not yet corrected to forward centre-of-mass velocity.</small><p>For the first fix, stay still under open sky with the ceramic antenna facing up. Small speed readings while stationary can be GPS noise.</p>
<a href="/download">Save recent GPS log</a><small style="display:block">The log holds recent messages only and clears when power is removed. Save it before unplugging.</small>
<details id="details"><summary>Raw GPS messages and how to read them</summary><p><b>GGA:</b> position fix, satellites used and HDOP. Fix quality 0 means no fix.<br><b>RMC:</b> A means valid navigation; V means invalid. Its speed is in knots; the display above converts it.<br><b>GSV:</b> satellites in view, which may not yet be usable for a fix.<br>The characters after * are a checksum used to detect corrupted messages.<br><b># PVT:</b> decoded binary navigation samples with measurement time, ground speed, estimated uncertainty and north/east/down velocity. Units are documented in the downloaded log.</p><pre id="raw">Open to load messages.</pre></details>
<script>
const el=id=>document.getElementById(id);
let rawAt=0,current=null,lastReceipt=0,lastBoot=null,busy=false,generation=0;
// Pitch inventory documented by Moorer, reproduced in the Cook/Wang Stanford example.
// Independently implemented synthesis and speed mapping; not a recording playback.
const CHORD_TARGETS=[37.5,75,150,300,600,900,1200,1500,1800,37.5,75,150,300,600,900,1200,1500,1800,37.5,75,150,300,600,900,1200,1800,150,300,900,1200];
const rand=i=>{const x=Math.sin((i+1)*127.1)*43758.5453;return x-Math.floor(x);};
const CHORD_STARTS=CHORD_TARGETS.map((_,i)=>155+190*rand(i));
function chordFrame(speed,target,band,time){
 const lower=target-band,upper=target+band;
 const q=speed<lower?Math.pow(Math.max(0,speed/lower),1.6):1;
 const over=Math.max(0,(speed-upper)/target);
 return CHORD_TARGETS.map((f,i)=>{
  const initial=CHORD_STARTS[i];
  const wander=initial*.16*Math.pow(1-q,2)*Math.sin(time*(.25+.65*rand(i+45))+i*2.4);
  let hz=initial+(f-initial)*q+wander;
  if(over>0){const slope=Math.max(-4,Math.min(4,(f-initial)/f));hz=f*Math.exp(slope*Math.min(over,1));}
  const cents=(rand(i+90)-.5)*5 + (over>0?(i%2?1:-1)*(70+100*rand(i+120))*Math.min(over/.15,2):0);
  return Math.max(20,Math.min(6000,hz*Math.pow(2,cents/1200)));
 });
}
let demoEnabled=false,demoSpeed=0,sweepStart=null,sweepTarget=6;
let audio=null,osc=null,gain=null,toneEnabled=false,audioStarting=false,voices=[],audioNodes=[];
let chosenTarget=6,chosenBand=.05,chosenSound='chord';
function silence(){if(gain&&audio){gain.gain.cancelScheduledValues(audio.currentTime);gain.gain.setValueAtTime(0,audio.currentTime);}}
function stopTone(){toneEnabled=false;silence();for(const v of voices){try{v.stop();v.disconnect();}catch(e){}}voices=[];osc=null;for(const n of audioNodes){try{n.disconnect();}catch(e){}}audioNodes=[];el('tone').textContent='Start sound';el('audioState').textContent='Sound off';for(const id of ['soundMode','targetSpeed','tolerance'])el(id).disabled=false;}
function makeEnsemble(){
 const bus=audio.createGain(),lowpass=audio.createBiquadFilter();lowpass.type='lowpass';lowpass.frequency.value=4400;lowpass.Q.value=.6;bus.connect(lowpass);
 const dry=audio.createGain();dry.gain.value=.86;lowpass.connect(dry);dry.connect(gain);
 const reverb=audio.createConvolver(),wet=audio.createGain();wet.gain.value=.14;
 const impulse=audio.createBuffer(2,Math.floor(audio.sampleRate*1.8),audio.sampleRate);
 for(let c=0;c<2;c++){const data=impulse.getChannelData(c);let noise=0;for(let i=0;i<data.length;i++){noise=.65*noise+.35*(2*rand(i+c*data.length+1000)-1);data[i]=noise*Math.exp(-5*i/data.length);}}
 reverb.buffer=impulse;lowpass.connect(reverb);reverb.connect(wet);wet.connect(gain);
 audioNodes.push(bus,lowpass,dry,reverb,wet);
 const real=new Float32Array(33),imag=new Float32Array(33);for(let k=1;k<33;k++)imag[k]=Math.pow(k,-1.15)*(k%2?1:-1);
 const wave=audio.createPeriodicWave(real,imag);
 const weights=CHORD_TARGETS.map(f=>f<=75?1.6:f>=1200?.7:1),sum=weights.reduce((a,b)=>a+b,0);
 for(let i=0;i<30;i++){
  const v=audio.createOscillator(),g=audio.createGain(),pan=audio.createStereoPanner();v.setPeriodicWave(wave);g.gain.value=weights[i]/sum;pan.pan.value=(rand(i+170)-.5)*1.6;
  v.frequency.value=CHORD_STARTS[i];v.connect(g);g.connect(pan);pan.connect(bus);v.start();voices.push(v);audioNodes.push(g,pan);
 }
}
function updateTone(d){
 if(!toneEnabled)return;
 if(document.hidden||!audio||audio.state!=='running'||d.selectedSpeed==null||d.age>=500){silence();el('audioState').textContent='Sound muted · waiting for fresh, usable speed';return;}
 const t=audio.currentTime,volume=Number(el('volume').value);
 if(chosenSound==='chord'){
  const frequencies=chordFrame(d.selectedSpeed,chosenTarget,chosenBand,t);
  voices.forEach((v,i)=>v.frequency.setTargetAtTime(frequencies[i],t,.045));
  const diff=d.selectedSpeed-chosenTarget;
  el('audioState').textContent=Math.abs(diff)<=chosenBand?'Chord locked · on target':diff<0?'Converging · '+(-diff).toFixed(2)+' m/s below target':'Past target · '+diff.toFixed(2)+' m/s above';
 }else{osc.frequency.setTargetAtTime(Math.min(1600,220+60*d.selectedSpeed),t,.04);el('audioState').textContent='Speed tone · '+Math.round(Math.min(1600,220+60*d.selectedSpeed))+' Hz';}
 const progress=Math.min(1,d.selectedSpeed/chosenTarget),swell=chosenSound==='chord'?.35+.65*progress:1;
 gain.gain.cancelScheduledValues(t);gain.gain.setTargetAtTime(volume*swell,t,.025);
 gain.gain.setTargetAtTime(0,t+Math.min(.30,Math.max(.01,(500-d.age)/1000)),.015);
}
el('tone').onclick=async()=>{
 if(imuTestActive(current)){el('audioState').textContent='Stop the IMU velocity test first.';return;}if(flyActive(current)){el('audioState').textContent='Stop the fly sprint before enabling continuous sound.';return;}if(audioStarting)return;
 if(toneEnabled){stopTone();return;}
 chosenSound=el('soundMode').value;chosenTarget=Number(el('targetSpeed').value);chosenBand=Number(el('tolerance').value);
 if(chosenSound==='chord'&&(!Number.isFinite(chosenTarget)||chosenTarget<.5||chosenTarget>15||!Number.isFinite(chosenBand)||chosenBand<0||chosenBand>.5||chosenBand>=chosenTarget)){el('audioState').textContent='Use a target from 0.5–15 m/s and a smaller band from 0–0.5 m/s.';return;}
 audioStarting=true;el('tone').disabled=true;
 try{
  if(!audio){const C=window.AudioContext||window.webkitAudioContext;audio=new C();gain=audio.createGain();gain.gain.value=0;gain.connect(audio.destination);}
  await audio.resume();if(audio.state!=='running'||document.hidden)throw Error('Keep this page visible and tap Start sound again.');
  if(chosenSound==='chord')makeEnsemble();else{osc=audio.createOscillator();osc.type='sine';osc.connect(gain);osc.start();voices.push(osc);}
  toneEnabled=true;el('tone').textContent='Mute sound';for(const id of ['soundMode','targetSpeed','tolerance'])el(id).disabled=true;
  if(demoEnabled)renderDemo();else if(current&&Date.now()-lastReceipt<500)updateTone({...current,age:current.age+Date.now()-lastReceipt});else{silence();el('audioState').textContent='Sound armed · waiting for GPS';}
 }catch(e){stopTone();el('audioState').textContent=e.message;}finally{audioStarting=false;el('tone').disabled=false;}
};
document.addEventListener('visibilitychange',()=>{if(document.hidden){stopTone();sweepStart=null;}});
window.addEventListener('pagehide',stopTone);
function unavailable(text){
 window.workoutDisconnect?.();
 el('imuState').textContent='Motion sensor status unavailable';el('imuAccel').textContent='Acceleration: —';el('imuGyro').textContent='Rotation: —';muteImuSound();el('imuSpeed').textContent='— m/s';el('imuVelocityAxes').textContent='Velocity X / Y / Z: —';el('imuZero').disabled=true;el('imuTestStop').disabled=true;el('imuTestState').textContent='Disconnected · reconnect to check test status.';el('captureStart').disabled=true;el('captureStop').disabled=true;el('captureMark').disabled=true;el('captureState').textContent='Disconnected · recording may continue on the ESP. Reconnect to check.';current=null;flySeen=null;silence();muteFly();el('flyStatus').textContent='Disconnected · device may still be recording; reconnect to check.';el('state').textContent=text;el('state').style.background='#70372f';
 for(const id of ['speed','sats','hdop','age','rate','accuracy'])el(id).textContent='—';
 el('kmh').textContent='— km/h';el('interval').textContent='No current measurements';el('configuration').textContent='';
 el('help').textContent='Check power and reconnect to NeedForSpeed Wi-Fi.';el('counts').textContent='Device disconnected.';
 el('start').disabled=true;el('stop').disabled=true;el('mode').disabled=true;
 el('coverage').textContent='Timer status unavailable. If the ESP is still powered, its timer continues. Reconnect to stop it.';
 el('filterNote').textContent='';if(toneEnabled)el('audioState').textContent='Tone muted · device disconnected';if(demoEnabled)renderDemo();
}
function render(d){
 const m=d.imu;
 if(m){el('imuState').textContent=(m.fresh?'LSM6DSV responding':m.message)+' · ID '+m.identity+' · '+m.readHz.toFixed(1)+' reads/s · '+m.interrupts+' data-ready signals';
 el('imuAccel').textContent='Acceleration X / Y / Z: '+m.accelG.map(v=>v==null?'—':v.toFixed(3)).join(' / ')+' g';
 el('imuGyro').textContent='Rotation X / Y / Z: '+m.gyroDps.map(v=>v==null?'—':v.toFixed(2)).join(' / ')+' °/s';}

 if(d.age==null||d.age>=500)d={...d,selectedSpeed:null};
 if(lastBoot&&lastBoot!==d.bootId){el('captureMessage').textContent='ESP restarted: any recording in memory was lost.';stopTone();stopImuSound();el('actionMessage').textContent='Device restarted; previous timer result was lost.';}
 lastBoot=d.bootId;current=d;lastReceipt=Date.now();
 el('state').textContent=d.fix?'Position fix acquired':d.fresh?'Receiving GPS · waiting for fix':'No fresh GPS data';
 el('state').style.background=d.fix?'#24573b':'#655025';
 el('help').textContent=d.selectedSpeed!=null?'Live GNSS speed estimate.':d.fix?'Speed unavailable: stale data or receiver uncertainty above 2 m/s.':'Keep the ceramic antenna facing open sky.';
 el('speed').textContent=d.selectedSpeed==null?'—':d.selectedSpeed.toFixed(2);
 el('kmh').textContent=d.selectedSpeed==null?'— km/h':(d.selectedSpeed*3.6).toFixed(1)+' km/h';
 el('sats').textContent=d.satellites??'—';el('hdop').textContent=d.hdop??'—';el('age').textContent=d.age==null?'—':(d.age/1000).toFixed(1)+' s';
 el('rate').textContent=d.measuredHz==null?'—':d.measuredHz.toFixed(1)+' Hz';el('interval').textContent=d.epochIntervalMs==null?'Waiting for measurements':d.epochIntervalMs+' ms between measurements';
 el('accuracy').textContent=d.speedAccuracy==null?'—':d.speedAccuracy.toFixed(2);
 el('configuration').textContent='Target: '+d.requestedHz+' Hz · '+d.configuration;
 el('counts').textContent=d.valid+' verified messages · '+d.bad+' rejected · powered '+d.uptime+' s';
 el('mode').value=d.mode;el('mode').disabled=busy||d.runActive;el('start').disabled=busy||d.runActive||d.selectedSpeed==null;el('stop').disabled=busy||!d.runActive;
 el('filterNote').textContent=d.mode==='smoothed'?(d.constrained?'Abrupt change limited by filter.':'Experimental smoothing active.'):d.mode==='responsive'?'Responsive: 90% current + 10% previous velocity; no acceleration cap.':'Original receiver ground speed selected.';
 el('timer').textContent=(d.elapsedMs/1000).toFixed(1)+' s · '+d.distanceM.toFixed(2)+' m'+(d.runActive?' · running':'')+(d.runHasResult?' · '+d.runMode:'');
 el('coverage').textContent=d.runHasResult?'Integrated '+(d.coveredMs/1000).toFixed(2)+' s; excluded '+(d.missingMs/1000).toFixed(2)+' s (gaps or timer edges). '+(d.missingMs>300?'Distance is incomplete. ':'')+d.limitedSamples+' filter-limited samples.':'Distance is an estimate, not a measured course length.';
 renderFly(d);renderAccel(d);renderImuTest(d);renderCapture(d);window.workoutStatus?.(d);
 if(demoEnabled){if(d.runActive||flyActive(d))exitDemo();else renderDemo();}else updateTone(d);
}
async function action(path,body=''){
 if(demoEnabled&&path==='/start'){el('actionMessage').textContent='Exit demo before starting a GPS timer.';return;}if(busy)return;generation++;busy=true;el('actionMessage').textContent='Sending…';el('start').disabled=true;el('stop').disabled=true;el('mode').disabled=true;
 try{const r=await fetch(path,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body,signal:AbortSignal.timeout(3000)});if(!r.ok)throw Error(await r.text());const d=await r.json();busy=false;render(d);el('actionMessage').textContent='';}
 catch(e){busy=false;el('actionMessage').textContent='Not confirmed: '+e.message+'. Check timer status before retrying.';}
}
el('mode').onchange=()=>action('/mode','value='+encodeURIComponent(el('mode').value));el('start').onclick=()=>action('/start');el('stop').onclick=()=>action('/stop');
function demoRatio(t){
 if(t<8)return Math.max(0,t/8);
 if(t<11)return 1;
 if(t<14)return 1+.2*(t-11)/3;
 if(t<16)return 1.2;
 if(t<19)return 1.2-.2*(t-16)/3;
 return 1;
}
function renderDemo(){
 if(!demoEnabled)return;
 el('state').textContent='INDOOR DEMO · simulated speed';el('state').style.background='#604483';
 el('help').textContent='Audio test only. Live GNSS data is not used for this sound.';
 el('speed').textContent=demoSpeed.toFixed(2);el('kmh').textContent=(demoSpeed*3.6).toFixed(1)+' km/h · simulated';
 el('demoValue').textContent=demoSpeed.toFixed(2)+' m/s · simulated';
 el('start').disabled=true;el('stop').disabled=true;el('mode').disabled=true;
 el('coverage').textContent='GPS distance timer disabled in demo. Any prior result is unchanged.';
 el('filterNote').textContent='Demo bypasses GPS and speed filters.';
 updateTone({selectedSpeed:demoSpeed,age:0});
}
function exitDemo(){
 demoEnabled=false;sweepStart=null;stopTone();el('demoControls').hidden=true;el('demoToggle').textContent='Enable demo';el('demoMessage').textContent='Demo off. Tap Start sound to resume live GPS audio.';
 if(current&&Date.now()-lastReceipt<500)render(current);else unavailable('Waiting for live GPS status');
}
el('demoToggle').onclick=()=>{
 if(demoEnabled){exitDemo();return;}
 if(busy||current?.capture?.active||current?.runActive||flyActive(current)||imuTestActive(current)){el('demoMessage').textContent='Stop the GPS timer first.';return;}
 // Require a known stopped timer so a lost connection cannot conceal an active run.
 if(!current||Date.now()-lastReceipt>=1500){el('demoMessage').textContent='Connect to the ESP first; no satellite fix is needed.';return;}
 stopTone();demoEnabled=true;demoSpeed=0;sweepStart=null;el('demoSpeed').value='0';el('demoControls').hidden=false;el('demoToggle').textContent='Exit demo';el('demoMessage').textContent='Demo enabled. Tap Start sound above.';renderDemo();
};
el('demoSpeed').oninput=()=>{sweepStart=null;demoSpeed=Number(el('demoSpeed').value);renderDemo();};
el('demoSweep').onclick=()=>{
 if(!demoEnabled)return;const target=toneEnabled?chosenTarget:Number(el('targetSpeed').value);
 if(!Number.isFinite(target)||target<.5||target>15){el('demoMessage').textContent='Set a target from 0.5–15 m/s first.';return;}
 sweepTarget=target;sweepStart=performance.now();el('demoMessage').textContent='22-second demo: accelerate → target → overshoot → return. Tap Start sound if muted.';
};
el('demoPause').onclick=()=>{sweepStart=null;el('demoMessage').textContent='Sweep stopped; slider controls test speed.';};
setInterval(()=>{
 if(!demoEnabled||document.hidden)return;
 if(sweepStart!==null){const seconds=(performance.now()-sweepStart)/1000;demoSpeed=sweepTarget*demoRatio(seconds);el('demoSpeed').value=String(demoSpeed);if(seconds>=22){sweepStart=null;el('demoMessage').textContent='Sweep finished at target speed.';}}
 renderDemo();
},100);

// Fly audio and graph are separate from continuous tone/demo. GNSS integration lives on ESP.
let flyContext=null,flyEnabled=false,flyVoices=[],flySeen=null,flyWarningAt=0;
function flyActive(d){return d?.flyState==='armed'||d?.flyState==='flying';}
function muteFly(){for(const o of flyVoices){try{o.stop();}catch(e){}}flyVoices=[];}
function flyBeep(kind){
 if(!flyEnabled||document.hidden||flyContext?.state!=='running')return;
 muteFly();const rampNotes=[440,554.37,659.25,880];
 const notes=kind==='preview'?rampNotes:kind.startsWith('ramp')?[rampNotes[Number(kind.slice(4))-1]]:kind==='start'?[880]:kind==='finish'?[660,880,1320]:kind==='slow'?[260,260]:kind==='fast'?[1400,1400,1400]:[440,220];
 const t=flyContext.currentTime,vol=Math.min(.3,Math.max(0,Number(el('flyVolume').value)||0));
 notes.forEach((hz,i)=>{const step=kind==='preview'?i+1:kind==='start'?4:kind.startsWith('ramp')?Number(kind.slice(4)):0;const duration=step?[.12,.18,.24,.45][step-1]:.14;const o=flyContext.createOscillator(),g=flyContext.createGain(),at=t+i*(kind==='preview'?.7:.18);o.type='sine';o.frequency.value=hz;o.connect(g);g.connect(flyContext.destination);g.gain.setValueAtTime(0,at);g.gain.linearRampToValueAtTime(vol,at+.008);g.gain.setValueAtTime(vol,at+duration-.03);g.gain.linearRampToValueAtTime(0,at+duration);o.start(at);o.stop(at+duration+.01);o.onended=()=>{o.disconnect();g.disconnect();};flyVoices.push(o);});
}
async function enableFlyAudio(){
 if(!flyContext){const C=window.AudioContext||window.webkitAudioContext;flyContext=new C();}
 await flyContext.resume();if(document.hidden||flyContext.state!=='running')throw Error('Keep Safari visible and tap Enable beeps.');
 flyEnabled=true;el('flyAudioStatus').textContent='Beeps enabled · low double = slow, high triple = fast.';
}
el('flyAudio').onclick=async()=>{if(imuTestActive(current)){el('flyAudioStatus').textContent='Stop the IMU velocity test first.';return;}try{stopTone();await enableFlyAudio();if(!flyActive(current)&&!['still','armed','running'].includes(current?.acceleration?.state))flyBeep(el('workoutKind').value==='acceleration'?'finish':'preview');}catch(e){el('flyAudioStatus').textContent=e.message;}};
document.addEventListener('visibilitychange',()=>{if(document.hidden){stopTone();sweepStart=null;muteFly();flyEnabled=false;el('flyAudioStatus').textContent='Audio paused in background. Tap Enable beeps on return; recording continues on the ESP.';}});
window.addEventListener('pagehide',()=>{muteFly();flyEnabled=false;});
function renderFly(d){
 if(!d.flyState)return;
 const active=flyActive(d),key=d.bootId+':'+d.flyId;

 if(active){el('mode').disabled=true;el('start').disabled=true;el('demoToggle').disabled=true;}else el('demoToggle').disabled=false;
 const labels={idle:'Ready.',armed:'Run-up · waiting for confident target speed',flying:'FLY · '+d.flyDistance.toFixed(1)+' / '+d.flyTarget+' m',complete:'FINISHED · '+d.flyTarget+' m in '+((d.flyFinish-d.flyZoneStart)/1000).toFixed(2)+' s',cancelled:'Cancelled · partial distance '+d.flyDistance.toFixed(1)+' m',interrupted:'Interrupted · GPS gap or session limit. Partial distance '+d.flyDistance.toFixed(1)+' m'};
 el('flyStatus').textContent=labels[d.flyState];
 if(flySeen?.key===key&&flySeen.state!==d.flyState){
  if(d.flyState==='flying'&&d.age<500)flyBeep('start');
  else if(d.flyState==='complete'&&d.age<500)flyBeep('finish');
  else if(d.flyState==='interrupted')flyBeep('error');
  else if(d.flyState==='cancelled')muteFly();
  flyWarningAt=Date.now();
 }
 if(flySeen?.key!==key)muteFly();
 // Do not replay a backlog after a page reload/disconnection or sudden speed jump.
 if(flySeen?.key===key&&d.flyState==='armed'&&d.age<500&&d.flyStage>(flySeen.stage??0)&&d.flyStage<=3)flyBeep('ramp'+d.flyStage);
 flySeen={key,state:d.flyState,stage:d.flyStage??0};
 if(d.flyState==='flying'&&d.selectedSpeed!=null&&d.age<500){
  let cue=d.selectedSpeed<d.flyLow?'slow':d.selectedSpeed>d.flyHigh?'fast':null;
  el('flyStatus').textContent+=cue==='slow'?' · TOO SLOW':cue==='fast'?' · TOO FAST':' · IN ZONE';
  if(cue&&Date.now()-flyWarningAt>=1200){flyBeep(cue);flyWarningAt=Date.now();}
 }

}

let accelSeen=null;
function renderAccel(d){const a=d.acceleration;if(!a)return;const key=d.bootId+':'+(d.capture?.id||0),states={idle:'',still:'Stand still · confirming zero speed',armed:'Ready · start running when you choose',running:'ACCEL · '+a.distance.toFixed(1)+' / '+a.target+' m',complete:'FINISHED · estimated '+a.target+' m',cancelled:'Stopped · partial acceleration recording',interrupted:'Interrupted · GNSS gap, turn or recording limit'};
 el('workoutLive').textContent=d.capture?.repKind==='acceleration'?states[a.state]:'';
 if(accelSeen?.key===key&&accelSeen.state!==a.state&&d.age<500){if(a.state==='complete')flyBeep('finish');else if(a.state==='interrupted')flyBeep('error');}
 accelSeen={key,state:a.state};
}


let imuAudio=null,imuOsc=null,imuGain=null,imuSoundOn=false,imuStarting=false;
function imuTestActive(d){return ['calibrating','running'].includes(d?.imu?.velocityTest?.state);}
function muteImuSound(){if(imuGain&&imuAudio){imuGain.gain.cancelScheduledValues(imuAudio.currentTime);imuGain.gain.setValueAtTime(0,imuAudio.currentTime);}}
function stopImuSound(){imuSoundOn=false;muteImuSound();if(imuOsc){try{imuOsc.stop();imuOsc.disconnect();}catch(e){}}imuOsc=null;if(imuGain){try{imuGain.disconnect();}catch(e){}}imuGain=null;el('imuSound').textContent='Enable sound';el('imuSoundState').textContent='Sound off';}
async function startImuSound(){
 if(imuStarting)return;imuStarting=true;
 try{
  stopTone();muteFly();flyEnabled=false;
  if(!imuAudio){const C=window.AudioContext||window.webkitAudioContext;imuAudio=new C();}
  await imuAudio.resume();if(document.hidden||imuAudio.state!=='running')throw Error('Keep Safari visible and tap Enable sound.');
  if(!imuOsc){imuGain=imuAudio.createGain();imuGain.gain.value=0;imuGain.connect(imuAudio.destination);imuOsc=imuAudio.createOscillator();imuOsc.type='sine';imuOsc.connect(imuGain);imuOsc.start();}
  imuSoundOn=true;el('imuSound').textContent='Mute sound';el('imuSoundState').textContent='Sound armed · zero while stationary to begin';
 }finally{imuStarting=false;}
}
function updateImuSound(d){
 if(!imuSoundOn)return;
 const m=d.imu,v=m?.velocityTest;
 if(document.hidden||!m?.fresh||v?.state!=='running'||v.speedMps==null||imuAudio.state!=='running'){
  muteImuSound();el('imuSoundState').textContent=v?.state==='calibrating'?'Calibrating · keep still':'Sound muted · waiting for a running IMU test';return;
 }
 const speed=Math.max(0,v.speedMps),hz=Math.min(2000,220+400*speed),t=imuAudio.currentTime;
 imuOsc.frequency.setTargetAtTime(hz,t,.035);
 const volume=Math.max(0,Math.min(.3,Number(el('imuVolume').value)||0));
 imuGain.gain.cancelScheduledValues(t);imuGain.gain.setTargetAtTime(speed<.02?0:volume,t,.02);imuGain.gain.setTargetAtTime(0,t+.3,.015);
 el('imuSoundState').textContent=speed<.02?'Near zero · quiet':'IMU speed tone · '+Math.round(hz)+' Hz';
}
el('imuZero').onclick=async()=>{
 if(busy||current?.capture?.active||current?.runActive||flyActive(current)||!current?.imu?.fresh)return;
 if(demoEnabled)exitDemo();
 try{await startImuSound();}catch(e){stopImuSound();el('imuSoundState').textContent=e.message;}
 await action('/imu/zero');
};
el('imuTestStop').onclick=()=>{stopImuSound();action('/imu/stop');};
el('imuSound').onclick=async()=>{if(imuSoundOn){stopImuSound();return;}if(current?.runActive||flyActive(current)){el('imuSoundState').textContent='Stop the GNSS session first.';return;}try{await startImuSound();if(current&&Date.now()-lastReceipt<500)updateImuSound(current);}catch(e){stopImuSound();el('imuSoundState').textContent=e.message;}};
function renderImuTest(d){
 const m=d.imu,v=m?.velocityTest,active=imuTestActive(d);
 el('imuZero').disabled=busy||!m?.fresh||d.runActive||flyActive(d);el('imuTestStop').disabled=busy||!active;
 if(v){
  const usable=m.fresh&&v.speedMps!=null;
  el('imuSpeed').textContent=usable?v.speedMps.toFixed(3)+' m/s':'— m/s';
  el('imuVelocityAxes').textContent='Velocity X / Y / Z: '+v.velocityMps.map(x=>usable&&x!=null?x.toFixed(3):'—').join(' / ')+' m/s';
  el('imuTestState').textContent=v.message+(v.state==='running'||v.state==='stopped'?' · '+(v.elapsedMs/1000).toFixed(1)+' s since zero':'');
 }
 if(active){el('start').disabled=true;el('demoToggle').disabled=true;}
 updateImuSound(d);
}
document.addEventListener('visibilitychange',()=>{if(document.hidden){stopTone();stopImuSound();sweepStart=null;muteFly();flyEnabled=false;el('flyAudioStatus').textContent='Audio paused in background. Tap Enable beeps on return; recording continues on the ESP.';el('imuSoundState').textContent='Audio paused in background · tap Enable sound to resume.';}});
window.addEventListener('pagehide',stopImuSound);


async function captureAction(path,body=''){
 await action(path,body);el('captureMessage').textContent=el('actionMessage').textContent;
}
el('captureStart').onclick=async()=>{
 if(busy)return;
 if(current?.capture?.hasData&&!window.confirm('Replace the previous recording? Download it first if you want to keep it.'))return;
 if(demoEnabled)exitDemo();stopTone();stopImuSound();muteFly();flyEnabled=false;
 const body='replace='+(current?.capture?.hasData?'1':'0')+'&indoor='+(el('captureIndoor').checked?'1':'0')+'&notes='+encodeURIComponent(el('captureNotes').value);
 await captureAction('/capture/start',body);
};
el('captureStop').onclick=()=>captureAction('/capture/stop');
el('captureMark').onclick=async()=>{await captureAction('/capture/mark','code='+encodeURIComponent(el('captureActivity').value));if(!el('actionMessage').textContent)el('captureMessage').textContent='Activity marker saved.';};
el('captureDownload').onclick=e=>{if(!current?.capture?.hasData||current?.capture?.active){e.preventDefault();el('captureMessage').textContent='Stop a recording before downloading.';}};
function renderCapture(d){
 const c=d.capture;if(!c)return;
 const ready=c.available&&d.imu?.fresh&&!d.runActive&&!flyActive(d)&&!imuTestActive(d);
 el('captureStart').disabled=busy||c.active||!ready;
 el('captureStop').disabled=busy||!c.active;el('captureMark').disabled=busy||!c.active;
 el('captureNotes').disabled=c.active;el('captureIndoor').disabled=c.active;el('captureActivity').disabled=!c.active;
 const seconds=c.elapsedMs/1000;
 el('captureState').textContent=!c.available?'Recording memory unavailable':c.active?'RECORDING · '+seconds.toFixed(1)+' / 180 s':c.hasData?'Recording '+c.id+' saved in device memory · '+seconds.toFixed(1)+' s · '+c.reason:'Ready · wait for outdoor GNSS fix, then Start';
 el('captureCounts').textContent=c.hasData?c.accelSamples+' acceleration + '+c.gyroSamples+' rotation + '+c.gnssSamples+' GNSS samples · '+c.clockChecks+' clock checks · '+c.markerCount+' events':'';
 el('captureHealth').textContent=c.hasData?c.fifoOverruns+' IMU buffer overruns · '+c.clips+' clipped readings · '+c.unknownTags+' unexpected tags · '+c.lostMarkers+' unsaved markers'+(d.fix?'':' · GNSS currently has no fix')+(c.bench?' · INDOOR BENCH recording':''):'';
 el('captureDownload').style.opacity=c.hasData&&!c.active?'1':'.4';
 if(c.active){for(const id of ['start','imuZero','demoToggle'])el(id).disabled=true;}
}

async function poll(){if(window.workoutBusy){setTimeout(poll,250);return;}const started=Date.now(),gen=generation;try{
 const r=await fetch('/status',{cache:'no-store',signal:AbortSignal.timeout(1500)});if(!r.ok)throw Error();const d=await r.json();if(d.age!=null)d.age+=Date.now()-started;if(!busy&&gen===generation)render(d);
 if(el('details').open&&Date.now()-rawAt>3000){rawAt=Date.now();fetch('/raw',{signal:AbortSignal.timeout(2500)}).then(r=>r.text()).then(t=>{el('raw').textContent=t;el('raw').scrollTop=el('raw').scrollHeight;}).catch(()=>{});}
 }catch(e){unavailable('Device disconnected');}finally{setTimeout(poll,Math.max(0,100-(Date.now()-started)));}}
poll();
</script><script src="/tradingview-5.0.8.js"></script><script src="/workout-core.js"></script><script src="/workout.js"></script></html>)HTML";
