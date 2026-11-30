(function(){
'use strict';
const A=window.NFSAnalysis,$=id=>document.getElementById(id);if(!A||!$('workoutPanel'))return;
let device=null,dbPromise=null,library=[],record=null,analysis=null,view=null,selection=null,cursor=null,lastAuto='',loading=false;
const saved=new Set();window.workoutHasSaved=k=>saved.has(k);window.workoutBusy=false;
function message(s){$('workoutMessage').textContent=s;}
function db(){if(!dbPromise)dbPromise=new Promise((resolve,reject)=>{if(!window.indexedDB){reject(Error('Phone library unavailable. Use Download raw file before starting another rep.'));return;}const q=indexedDB.open('NeedForSpeed-workouts-v1',1);q.onupgradeneeded=()=>q.result.createObjectStore('reps',{keyPath:'key'});q.onerror=()=>reject(q.error);q.onsuccess=()=>resolve(q.result);});return dbPromise;}
async function store(r){const d=await db();await new Promise((resolve,reject)=>{const t=d.transaction('reps','readwrite');t.objectStore('reps').put(r);t.oncomplete=resolve;t.onerror=()=>reject(t.error);t.onabort=()=>reject(t.error||Error('Phone storage full'));});}
async function list(){try{const d=await db();library=await new Promise((resolve,reject)=>{const q=d.transaction('reps').objectStore('reps').getAll();q.onsuccess=()=>resolve(q.result);q.onerror=()=>reject(q.error);});library.sort((a,b)=>b.savedAt-a.savedAt);for(const r of library)saved.add(r.key);const select=$('workoutSaved');select.textContent='';for(const r of library){const op=document.createElement('option');op.value=r.key;op.textContent=new Date(r.savedAt).toLocaleTimeString()+' · '+r.kind+' · '+(r.bytes/1e6).toFixed(2)+' MB';select.appendChild(op);}if(record)select.value=record.key;
 const bytes=library.reduce((s,r)=>s+r.bytes,0);$('workoutStorage').textContent=library.length+' reps saved on this phone · '+(bytes/1e6).toFixed(2)+' MB. Raw data ~0.9 MB/min. Back up the workout before clearing browser data.';
 $('workoutBackup').disabled=!library.length;$('workoutDelete').disabled=!record||!saved.has(record.key);
 if(navigator.storage?.estimate){const e=await navigator.storage.estimate();if(e.quota)$('workoutStorage').textContent+=' Browser quota remaining approximately '+Math.max(0,(e.quota-(e.usage||0))/1e6).toFixed(0)+' MB.';}
 }catch(e){$('workoutStorage').textContent='Phone library unavailable: '+e.message+' Download raw files manually.';}}
function key(d){return d.bootId+':'+d.capture.id;}
function config(){const kind=$('workoutKind').value;return {kind,metres:kind==='free'?10:Number($('workoutMetres').value),...(kind==='fly'?{low:Number($('workoutLow').value),high:Number($('workoutHigh').value)}:{})};}
function repFields(){const kind=$('workoutKind').value,fly=kind==='fly';$('workoutFlySettings').hidden=!fly;$('workoutFlyCues').hidden=!fly;$('workoutAudioSettings').hidden=kind==='free';$('workoutDistanceSettings').hidden=kind==='free';$('workoutMetres').min=fly?'5':'1';
 $('workoutStart').textContent=fly?'Start fly sprint':kind==='acceleration'?'Start acceleration rep':'Start recording';
 $('workoutInstructions').textContent=fly?'Start records the run-up and enables live beeps. After the finish signal, raw recording continues for 2 seconds, then saves here for detailed review. Keep Safari visible and wait for Saved before another rep. Stop & save retains a partial rep.':kind==='acceleration'?'Stand still until Ready, then accelerate. A finish sound marks the live distance estimate. Recording saves automatically 2 seconds later; keep Safari visible for sound. Post-rep timing may differ. Stop & save retains a partial rep.':'Record freely for up to 3 minutes, then Stop & save. Raw GNSS and IMU remain available for analysis.';
}
function setConfig(c){$('workoutKind').value=c.kind;$('workoutMetres').value=c.metres;if(c.kind==='fly'){$('workoutLow').value=c.low;$('workoutHigh').value=c.high;}repFields();}
$('workoutKind').onchange=repFields;
function show(r){record=r;const data=A.parse(r.buffer);analysis=A.analyze(data,r.config);if(!device?.capture?.active)setConfig(analysis.config);const pts=analysis.points;view=pts.length?[pts[0].t,pts[pts.length-1].t]:null;cursor=null;const res=analysis.result;selection=res?.complete?[res.start,res.finish]:view?.slice();
 $('workoutResult').textContent=(analysis.config.kind==='fly'?'Fly · ':analysis.config.kind==='acceleration'?'Acceleration · ':'Free recording · ')+(res?.complete?analysis.config.metres+' m · '+res.elapsed.toFixed(2)+' s · '+res.average.toFixed(2)+' m/s average':res?'Target not completed · '+res.distance.toFixed(1)+' m':'Recording saved · no completed rep identified');
 const direction=analysis.directionDeg==null?'Direction unavailable':analysis.directionDeg.toFixed(0)+'° running direction (0° N, 90° E)';
 $('workoutMethod').textContent=direction+'. '+(res?.source||'Select rep type and Reanalyse.')+'. '+analysis.note;
 $('workoutWarnings').textContent=analysis.warnings.join('. ')+(res?.methodDifference!=null?' Raw-versus-filtered time difference '+Math.abs(res.methodDifference).toFixed(2)+' s; this is sensitivity, not an accuracy bound.':'');
 $('workoutPlotArea').hidden=false;rangeInputs();draw();$('workoutSaved').value=r.key;$('workoutDelete').disabled=!saved.has(r.key);
}
async function saveDevice(){
 if(loading||!device?.capture?.hasData||device.capture.active)return;loading=true;window.workoutBusy=true;controls();message('Transferring raw recording… keep this page open and the ESP powered.');
 const expected=key(device);
 try{const response=await fetch('/capture/binary',{cache:'no-store',signal:AbortSignal.timeout(90000)});if(!response.ok)throw Error(await response.text());const buffer=await response.arrayBuffer(),data=A.parse(buffer);if(data.meta.bootId+':'+data.meta.capture.id!==expected)throw Error('Device recording changed during transfer');
  const c=data.meta.capture,r={key:expected,savedAt:Date.now(),kind:c.repKind||'free',config:{kind:c.repKind||'free',metres:c.targetMetres||10,low:c.targetLow||6,high:c.targetHigh||7},buffer,bytes:buffer.byteLength};record=r;
  try{await store(r);saved.add(expected);message('Saved on this phone. Result calculated below. Download a workout backup when finished.');await list();}catch(e){message('NOT saved in phone library: '+e.message+'. Tap Download raw file before replacing this recording.');}
  show(r);
 }catch(e){message('Transfer failed: '+e.message+'. The stopped recording remains on the ESP. Tap Save / retry before starting another rep.');}
 finally{loading=false;window.workoutBusy=false;controls();}
}
function controls(){const c=device?.capture,active=!!c?.active,occupied=device?.runActive||['armed','flying'].includes(device?.flyState)||['calibrating','running'].includes(device?.imu?.velocityTest?.state);
 $('workoutStart').disabled=loading||!device||active||occupied||!c?.available||!device.imu?.fresh||!device.fix||device.measuredHz<8;
 $('workoutStop').disabled=loading||!active;$('workoutSave').disabled=loading||!c?.hasData||active;
 for(const id of ['workoutKind','workoutMetres','workoutLow','workoutHigh','workoutPeak'])$(id).disabled=loading||active;
 $('workoutReanalyze').disabled=loading||active||!record;
 $('workoutRaw').disabled=!record||loading;$('workoutCurve').disabled=!analysis||loading;
}
window.workoutStatus=d=>{const previous=device;device=d;controls();const c=d.capture;if(!c)return;if(c.active){setConfig({kind:c.repKind||'free',metres:c.targetMetres||10,low:c.targetLow||6,high:c.targetHigh||7});}
 $('workoutState').textContent=c.active?'Recording '+(c.repKind||'free')+' · '+(c.elapsedMs/1000).toFixed(1)+' / 180 s · '+((c.repKind==='fly'||c.repKind==='acceleration')?'Saves automatically after the finish; Stop & save keeps a partial rep.':'Stop once you have finished and slowed down.'):c.hasData?'Stopped · '+(c.elapsedMs/1000).toFixed(1)+' s retained on ESP':'Ready · choose a rep type and Start.';
 // Save after a manual stop or time-limit stop, including reconnect to a stopped recording.
 if(c.hasData&&!c.active&&!saved.has(key(d))&&lastAuto!==key(d)&&!loading){lastAuto=key(d);saveDevice();}
 if(previous&&previous.bootId!==d.bootId)message('ESP restarted. Phone-saved reps are retained; any unsaved device recording was lost.');
};
window.workoutDisconnect=()=>{device=null;controls();$('workoutState').textContent='Device disconnected. Its recording may continue. Reconnect to stop/save; phone-saved reps remain available here.';};
$('workoutStart').onclick=async()=>{if($('workoutStart').disabled)return;
 if(device.capture.hasData&&!saved.has(key(device))&&!confirm('The current ESP recording has not been saved in this phone library. Download it first. Replace it anyway?'))return;
 const c=config();if(!Number.isFinite(c.metres)||c.metres<(c.kind==='fly'?5:1)||c.metres>1000||(c.kind==='fly'&&(!Number.isFinite(c.low)||!Number.isFinite(c.high)||c.low<.5||c.high<c.low||c.high>20))){message('Use distance 1–1000 m (fly minimum 5 m); fly reps need a valid 0.5–20 m/s zone.');return;}
 const peakText=$('workoutPeak').value.trim();if(c.kind==='fly'&&peakText&&(!Number.isFinite(Number(peakText))||Number(peakText)<=c.low||Number(peakText)>30)){message('Estimated top speed must exceed the fly minimum and be at most 30 m/s.');return;}
 try{stopTone();stopImuSound();muteFly();if(demoEnabled)exitDemo();
  let path='/capture/start',fields={replace:'1',kind:c.kind,metres:c.metres,notes:$('captureNotes').value};
  if(c.kind!=='free')await enableFlyAudio();
  if(c.kind==='fly'){path='/fly/start';fields={replace:'1',low:c.low,high:c.high,metres:c.metres,peak:peakText};}
  const r=await fetch(path,{method:'POST',body:new URLSearchParams(fields)});if(!r.ok)throw Error(await r.text());const d=await r.json();render(d);
  message(c.kind==='fly'?'Fly recording and beeps started. Detailed review appears here after finish and save.':c.kind==='acceleration'?'Stand still until Ready, then run. A finish sound marks estimated distance; saving follows automatically.':'Recording. Stop & save when finished.');

 }catch(e){message(e.message);}
};
$('workoutStop').onclick=async()=>{try{const r=await fetch('/capture/stop',{method:'POST'});if(!r.ok)throw Error(await r.text());render(await r.json());await saveDevice();}catch(e){message(e.message);}};
$('workoutSave').onclick=saveDevice;
$('workoutSaved').onchange=()=>{const r=library.find(r=>r.key===$('workoutSaved').value);if(r)show(r);};
$('workoutReanalyze').onclick=()=>{if(record){try{record={...record,config:config()};show(record);message('Reanalysed on phone; original raw data is unchanged. Downloaded raw files retain the original recording settings.');}catch(e){message(e.message);}}};
function download(blob,name){const url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=name;document.body.appendChild(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),60000);}
$('workoutRaw').onclick=()=>{if(record){download(new Blob([record.buffer],{type:'application/octet-stream'}),'NeedForSpeed-'+record.key.replace(':','-')+'.nfs');message('Raw file download requested. Check Safari Downloads / Files to confirm it finished.');}};
$('workoutCurve').onclick=()=>{if(!analysis)return;const text='# NeedForSpeed phone analysis v2\n# '+JSON.stringify({config:analysis.config,result:analysis.result,warnings:analysis.warnings,note:analysis.note})+'\ntime_s,raw_horizontal_mps,estimated_forward_mps,north_mps,east_mps,down_mps,sacc_mps,heading_deg,valid\n'+analysis.points.map(p=>[p.t,p.raw,p.estimated??'',p.north,p.east,p.down,p.sacc,p.heading,p.usable?1:0].join(',')).join('\n');download(new Blob([text],{type:'text/csv'}),'NeedForSpeed-curve.csv');};
function crc32(bytes){let c=0xffffffff;for(const b of bytes){c^=b;for(let k=0;k<8;k++)c=(c>>>1)^((c&1)?0xedb88320:0);}return(c^0xffffffff)>>>0;}
function zip(records){const parts=[],central=[];let offset=0,centralBytes=0;const enc=new TextEncoder();
 for(const r of records){const name=enc.encode('NeedForSpeed-'+r.key.replace(':','-')+'.nfs'),data=new Uint8Array(r.buffer),crc=crc32(data),header=new Uint8Array(30+name.length),v=new DataView(header.buffer);v.setUint32(0,0x04034b50,true);v.setUint16(4,20,true);v.setUint32(14,crc,true);v.setUint32(18,data.length,true);v.setUint32(22,data.length,true);v.setUint16(26,name.length,true);header.set(name,30);parts.push(header,data);
  const center=new Uint8Array(46+name.length),w=new DataView(center.buffer);w.setUint32(0,0x02014b50,true);w.setUint16(4,20,true);w.setUint16(6,20,true);w.setUint32(16,crc,true);w.setUint32(20,data.length,true);w.setUint32(24,data.length,true);w.setUint16(28,name.length,true);w.setUint32(42,offset,true);center.set(name,46);central.push(center);centralBytes+=center.length;offset+=header.length+data.length;
 }
 const end=new Uint8Array(22),v=new DataView(end.buffer);v.setUint32(0,0x06054b50,true);v.setUint16(8,records.length,true);v.setUint16(10,records.length,true);v.setUint32(12,centralBytes,true);v.setUint32(16,offset,true);return new Blob([...parts,...central,end],{type:'application/zip'});
}
$('workoutBackup').onclick=()=>{if(!library.length)return;download(zip(library),'NeedForSpeed-workout-'+new Date().toISOString().slice(0,10)+'.zip');message('Workout backup download requested. Confirm the ZIP is in Files before deleting anything. It contains every saved raw rep.');};
$('workoutDelete').onclick=async()=>{if(!record||!confirm('Delete this rep from the phone library? Keep a downloaded raw file or workout backup first.'))return;try{const d=await db(),k=record.key;await new Promise((resolve,reject)=>{const t=d.transaction('reps','readwrite');t.objectStore('reps').delete(k);t.oncomplete=resolve;t.onerror=()=>reject(t.error);});saved.delete(k);await list();message('Deleted from this phone library.');}catch(e){message(e.message);}};
function rangeInputs(){if(!selection||!analysis?.points.length)return;const p=analysis.points,min=p[0].t,max=p.at(-1).t;for(const id of ['workoutFrom','workoutTo','workoutRangeStart','workoutRangeEnd']){$(id).min=min;$(id).max=max;$(id).step=.01;}for(const id of ['workoutFrom','workoutRangeStart'])$(id).value=selection[0].toFixed(2);for(const id of ['workoutTo','workoutRangeEnd'])$(id).value=selection[1].toFixed(2);}
function selectRange(lo,hi){if(!analysis?.points.length)return;const p=analysis.points,min=p[0].t,max=p.at(-1).t;lo=Math.max(min,Math.min(max-.01,lo));hi=Math.min(max,Math.max(lo+.01,hi));selection=[lo,hi];rangeInputs();showRangeStats();}
function setView(lo,hi){if(!analysis?.points.length)return;const p=analysis.points,a=p[0].t,b=p[p.length-1].t,span=Math.min(b-a,Math.max(.2,hi-lo));lo=Math.max(a,Math.min(b-span,lo));view=[lo,lo+span];rangeInputs();draw();}
for(const id of ['workoutFrom','workoutTo'])$(id).onchange=()=>selectRange(Number($('workoutFrom').value),Number($('workoutTo').value));
$('workoutRangeStart').oninput=()=>selectRange(Math.min(Number($('workoutRangeStart').value),selection[1]-.01),selection[1]);
$('workoutRangeEnd').oninput=()=>selectRange(selection[0],Math.max(Number($('workoutRangeEnd').value),selection[0]+.01));
$('workoutSelectionFull').onclick=()=>selectRange(analysis.points[0].t,analysis.points.at(-1).t);
$('workoutSelectionRep').onclick=()=>{if(analysis.result?.complete)selectRange(analysis.result.start,analysis.result.finish);};
$('workoutSelectionZoom').onclick=()=>{if(selection)setView(...selection);};
$('workoutDistanceSource').onchange=showRangeStats;$('workoutFit').onchange=showRangeStats;$('workoutFitSource').onchange=()=>{trendKey='';showRangeStats();};$('workoutFitWindow').oninput=()=>{trendKey='';showRangeStats();};
$('workoutZoomIn').onclick=()=>{if(view){const c=(view[0]+view[1])/2,s=(view[1]-view[0])/4;setView(c-s,c+s);}};
$('workoutZoomOut').onclick=()=>{if(view){const c=(view[0]+view[1])/2,s=view[1]-view[0];setView(c-s,c+s);}};
$('workoutReset').onclick=()=>{if(analysis?.points.length)setView(analysis.points[0].t,analysis.points.at(-1).t);};
$('workoutFocus').onclick=()=>{if(analysis?.result?.complete)setView(Math.max(analysis.points[0].t,analysis.result.start-1),analysis.result.finish+1);};
let plot=null,plotAnalysis=null,rawLine=null,estimateLine=null,plotMarkers=null,fitLine=null,rangeMarkers=null,trendCache=null,trendKey="";const CHART_EPOCH=1700000000;
function showRangeStats(){
 if(!analysis||!selection)return;const span=selection[1]-selection[0],key=$('workoutDistanceSource').value||'estimated',source=$('workoutFitSource').value||'estimated',seconds=Number($('workoutFitWindow').value)||.8;const cacheKey=source+':'+seconds;
 if(trendCache?.analysis!==analysis||trendKey!==cacheKey){const fitted=A.smoothFit(analysis.points,source,seconds);trendCache={analysis,points:analysis.points.map((p,i)=>({...p,trend:fitted[i].value})),curve:fitted};trendKey=cacheKey;}
 const r=A.rangeStats(key==='trend'?trendCache.points:analysis.points,...selection,key);
 $('workoutRange').textContent='A '+selection[0].toFixed(2)+' s → B '+selection[1].toFixed(2)+' s · '+span.toFixed(2)+' s · '+(r.covered?'integrated '+r.distance.toFixed(2)+' m · average '+r.average.toFixed(2)+' m/s':'distance unavailable')+(r.gap?' · gaps: only '+r.covered.toFixed(2)+' s covered':'')+(key==='raw'?' · raw horizontal distance includes lateral motion':key==='trend'?' · fitted-curve integral':' · estimated forward distance');
 const visible=$('workoutFit').checked||key==='trend';
 if(fitLine)fitLine.setData(visible?trendCache.curve.map(p=>p.value==null?{time:CHART_EPOCH+p.t}:{time:CHART_EPOCH+p.t,value:p.value}):[]);
 $('workoutFitNote').textContent=visible?'Smooth best-fit curve · local quadratic fit · '+seconds.toFixed(1)+' s window. Larger windows suppress more jitter and real stride variation. '+(key==='trend'?'Distance integrates this fitted curve.':'Distance uses the selected source, not the fitted curve.') :'';
 if(rangeMarkers){const markers=selection.map((t,i)=>{const valid=analysis.points.filter(p=>p.usable);if(!valid.length)return null;const point=valid.reduce((a,b)=>Math.abs(a.t-t)<Math.abs(b.t-t)?a:b);return {time:CHART_EPOCH+point.t,position:'belowBar',color:'#ffcf66',shape:'arrowUp',text:i?'B':'A'};}).filter(Boolean);rangeMarkers.setMarkers(markers);}
}
function draw(){
 if(!analysis||!view||!window.LightweightCharts)return;const requested=view.slice();
 if(!plot){const L=window.LightweightCharts;
  plot=L.createChart($('workoutGraph'),{autoSize:true,layout:{background:{type:'solid',color:'#101820'},textColor:'#bdcbd6',attributionLogo:true},grid:{vertLines:{color:'#354452'},horzLines:{color:'#354452'}},crosshair:{mode:L.CrosshairMode.Normal},rightPriceScale:{borderColor:'#354452'},timeScale:{timeVisible:true,secondsVisible:true,fixLeftEdge:true,fixRightEdge:true,borderColor:'#354452',tickMarkFormatter:t=>(t-CHART_EPOCH).toFixed(2)+' s'},localization:{timeFormatter:t=>(t-CHART_EPOCH).toFixed(3)+' s',priceFormatter:v=>v.toFixed(2)+' m/s'},handleScroll:{mouseWheel:true,pressedMouseMove:true,horzTouchDrag:true,vertTouchDrag:false},handleScale:{mouseWheel:true,pinch:true,axisPressedMouseMove:{time:true,price:true}}});
  rawLine=plot.addSeries(L.LineSeries,{color:'#8a9ba8',lineWidth:1,priceLineVisible:false,lastValueVisible:false});
  estimateLine=plot.addSeries(L.LineSeries,{color:'#b7f5c5',lineWidth:2,priceLineVisible:false,lastValueVisible:false});
  plotMarkers=L.createSeriesMarkers(estimateLine,[]);rangeMarkers=L.createSeriesMarkers(rawLine,[]);fitLine=plot.addSeries(L.LineSeries,{color:'#ffcf66',lineWidth:2,lineStyle:L.LineStyle.Dashed,priceLineVisible:false,lastValueVisible:false,crosshairMarkerVisible:false});
  plot.timeScale().subscribeVisibleTimeRangeChange(range=>{if(!range||!analysis?.points.length)return;const points=analysis.points;view=[Math.max(points[0].t,range.from-CHART_EPOCH),Math.min(points.at(-1).t,range.to-CHART_EPOCH)];});
  plot.subscribeCrosshairMove(p=>{if(typeof p.time!=='number'||!analysis?.points.length)return;cursor=p.time-CHART_EPOCH;const point=analysis.points.reduce((a,b)=>Math.abs(a.t-cursor)<Math.abs(b.t-cursor)?a:b);
   $('workoutPoint').textContent=point.t.toFixed(3)+' s · raw '+point.raw.toFixed(3)+' m/s · estimate '+(point.estimated==null?'unavailable':point.estimated.toFixed(3)+' m/s')+' · reported sAcc '+point.sacc.toFixed(3)+' m/s · N '+point.north.toFixed(3)+' / E '+point.east.toFixed(3)+' m/s'+(!point.usable?' · INVALID':'');
  });
 }
 if(plotAnalysis!==analysis){plotAnalysis=analysis;
  const data=key=>analysis.points.map(p=>{const point={time:CHART_EPOCH+p.t};if(p.usable&&Number.isFinite(p[key]))point.value=p[key];return point;});
  rawLine.setData(data('raw'));estimateLine.setData(data('estimated'));
  if(draw.zoneLines)for(const line of draw.zoneLines)estimateLine.removePriceLine(line);
  draw.zoneLines=(analysis.config.kind==='fly'?[analysis.config.low,analysis.config.high]:[]).map((price,i)=>estimateLine.createPriceLine({price,color:'#547dad',lineWidth:1,lineStyle:LightweightCharts.LineStyle.Dashed,axisLabelVisible:true,title:i?'Zone max':'Zone min'}));
  const markers=[];for(const [time,label] of [[analysis.result?.start,'Start'],[analysis.result?.finish,'Finish']])if(time!=null){const p=analysis.points.reduce((a,b)=>Math.abs(a.t-time)<Math.abs(b.t-time)?a:b);markers.push({time:CHART_EPOCH+p.t,position:'aboveBar',color:'#ffcf66',shape:'arrowDown',text:label});}
  plotMarkers.setMarkers(markers);
 }
 showRangeStats();view=requested;if(view[1]>view[0])plot.timeScale().setVisibleRange({from:CHART_EPOCH+view[0],to:CHART_EPOCH+view[1]});
}
// Export pure ZIP builder only for local verification; no network dependency.
window.NFSWorkoutZip=zip;
list().then(()=>{if(library.length&&!record){show(library[0]);controls();}});
repFields();controls();
})();
