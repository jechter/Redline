'use strict';
const $ = id => document.getElementById(id);
const canvas = $('canvas');
let runtime, scene, view = 'studio', car = 0, auto = false, driveFaultReported = false;
let yaw = .7, pitch = .25, distance = 7, target = [0,.65,0], bytes = 0, loaded = 0, total = 1;
function fail(error) {
  if(view==='drive'&&runtime){clearDriveInput();runtime._rl_drive_pause(1);}
  console.error(error); $('status').textContent = window.redlinePreview?'Preview stopped after an error':'Preview could not start';
  $('error').textContent = error.message || String(error); $('progress').hidden = true;
}
function resize() {
  const r = canvas.getBoundingClientRect(), dpr = Math.min(devicePixelRatio || 1, 2);
  canvas.width = Math.max(1, Math.round(r.width*dpr)); canvas.height = Math.max(1, Math.round(r.height*dpr));
}
new ResizeObserver(resize).observe(canvas);
canvas.addEventListener('webglcontextlost', event => {event.preventDefault(); fail(new Error('Graphics context lost. Reload this page to rebuild GPU resources.'));});
async function fetchFile(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(`Missing asset: ${url} (${response.status})`);
  const data = await response.arrayBuffer(); bytes += data.byteLength; loaded++;
  $('progress').value = Math.round(100*loaded/total);
  $('status').textContent = `Loading original assets ${loaded} / ${total}`;
  return data;
}
async function parallel(items, worker) {
  let next=0; const results = new Array(items.length);
  await Promise.all(Array.from({length:Math.min(6, items.length)}, async()=>{
    while(next<items.length) {const i=next++;results[i]=await worker(items[i],i);}
  }));
  return results;
}
function withBytes(data, fn) {
  const ptr=runtime._malloc(data.byteLength || 1);
  if(!ptr)throw new Error('WebAssembly memory allocation failed');
  try {runtime.HEAPU8.set(new Uint8Array(data),ptr);return fn(ptr);} finally {runtime._free(ptr);}
}
function camera() {
  runtime._rl_camera(view==='drive'?101:view==='city'?100:car,yaw,pitch,distance,...target);
}
function reset() {
  if(view==='drive') {yaw=0;pitch=.25;distance=$('opponent').value==='-1'?11:16;target=[0,0,0];}
  else if(view==='city') {yaw=.85;pitch=.6;distance=850;target=[-15,0,-115];}
  else {yaw=.7;pitch=.25;distance=7;target=[0,.65,0];}
  camera();
}
function selectView(next) {
  if(view==='drive'&&next!=='drive'){clearDriveInput();runtime._rl_drive_stop();}
  view=next; $('studio').setAttribute('aria-pressed',String(view==='studio'));
  $('city').setAttribute('aria-pressed',String(view==='city'));
  $('drive').setAttribute('aria-pressed',String(view==='drive'));
  $('car').disabled=view==='city';
  $('rotate').disabled=view==='drive';
  $('driving').hidden=view!=='drive';
  for(const button of document.querySelectorAll('[data-drive-key]'))button.disabled=view==='drive'&&$('driver').value==='1';
  $('caption').textContent=view==='drive'?($('driver').value==='1'?'Watching original AI · R reset · P pause · Drag camera':'W/A/S/D · Space handbrake · R reset · P pause · Drag camera'):'Drag to orbit · Scroll / pinch to zoom · Shift-drag to pan';
  $('contact').hidden=view!=='city';
  $('title').textContent=view==='city'?scene.track.name:view==='drive'?scene.cars[car].name+($('driver').value==='1'?' · AI demo':$('opponent').value==='-1'?' · solo race':' · race'):scene.cars[car].name;
  $('sceneLabel').textContent=view==='city'?'Original track geometry':view==='drive'?'Original physics · 75 Hz':'Original vehicle geometry';
  $('status').textContent=view==='drive'?'Original physics · AI + scenery + race rules':'Ready · Original assets / WASM renderer';
  $('mass').textContent=Math.round(runtime._rl_car_value(car,0)).toLocaleString()+' kg';
  $('power').textContent=Math.round(runtime._rl_car_value(car,1)/1000)+' kW';
  reset();
  if(view==='city')updateProbe(false);
}
$('studio').onclick=()=>selectView('studio');$('city').onclick=()=>selectView('city');
$('car').onchange=()=>{car=Number($('car').value);if(view==='drive')startDrive();else selectView('studio');};
$('reset').onclick=reset;$('rotate').onclick=()=>{auto=!auto;$('rotate').setAttribute('aria-pressed',String(auto));};
function updateProbe(focus) {
  const sample=Number($('probe').value),ptr=runtime._rl_road_probe(sample);
  if(!ptr)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
  const result=Array.from(runtime.HEAPF32.subarray(ptr/4,ptr/4+10));
  $('probeIndex').textContent=sample.toFixed(1);
  $('ground').textContent=result[1].toFixed(2)+' m';$('surface').textContent=String(Math.round(result[8]));
  $('normal').textContent=result.slice(3,6).map(x=>x.toFixed(2)).join(', ');
  if(focus){target=result.slice(0,3);distance=32;yaw=.8;pitch=.45;camera();}
  window.redlineProbe=result;
}
$('probe').oninput=()=>{try{updateProbe(true);}catch(error){fail(error);}};
$('focusProbe').onclick=()=>{try{updateProbe(true);}catch(error){fail(error);}};
const driveKeys=new Set();
function sendDriveInput(){
  const held=(...keys)=>keys.some(key=>driveKeys.has(key));
  runtime._rl_drive_input((held('KeyW','ArrowUp')?1:0)|(held('KeyS','ArrowDown')?2:0)|(held('KeyA','ArrowLeft')?4:0)|(held('KeyD','ArrowRight')?8:0)|(held('Space')?16:0));
}
function clearDriveInput(){driveKeys.clear();if(runtime)runtime._rl_drive_input(0);document.querySelectorAll('[data-drive-key]').forEach(button=>button.setAttribute('aria-pressed','false'));}
function driveState(){const ptr=runtime._rl_drive_state();return ptr?Array.from(runtime.HEAPF32.subarray(ptr/4,ptr/4+14)):null;}
function pauseDrive(paused){if(view!=='drive')return;clearDriveInput();runtime._rl_drive_pause(paused?1:0);$('pauseDrive').textContent=paused?'Resume · P':'Pause · P';}
function startDrive(){
  clearDriveInput();driveFaultReported=false;$('error').textContent='';auto=false;$('rotate').setAttribute('aria-pressed','false');
  if(!runtime._rl_race_start(car,Number($('laps').value),Number($('opponent').value),Number($('driver').value))){fail(new Error(runtime.UTF8ToString(runtime._rl_runtime_error())));return;}
  selectView('drive');$('pauseDrive').textContent='Pause · P';canvas.focus();
}
$('drive').onclick=startDrive;$('restartDrive').onclick=startDrive;
for(const id of ['laps','opponent','driver'])$(id).onchange=()=>{if(view==='drive')startDrive();};
$('pauseDrive').onclick=()=>{const state=driveState();pauseDrive(!state?.[11]);};
window.addEventListener('keydown',event=>{
  if(view!=='drive'||/^(INPUT|SELECT)$/.test(event.target.tagName))return;
  if(['KeyW','KeyS','KeyA','KeyD','ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Space'].includes(event.code)){event.preventDefault();driveKeys.add(event.code);sendDriveInput();}
  if(!event.repeat&&event.code==='KeyR'){event.preventDefault();startDrive();}
  if(!event.repeat&&event.code==='KeyP'){event.preventDefault();const state=driveState();pauseDrive(!state?.[11]);}
});
window.addEventListener('keyup',event=>{if(driveKeys.delete(event.code)&&runtime)sendDriveInput();});
window.addEventListener('blur',()=>{if(view==='drive')pauseDrive(true);});
document.addEventListener('visibilitychange',()=>{if(document.hidden&&view==='drive')pauseDrive(true);});
for(const button of document.querySelectorAll('[data-drive-key]')){
  button.style.touchAction='none';
  button.onpointerdown=event=>{event.preventDefault();button.setPointerCapture(event.pointerId);driveKeys.add(button.dataset.driveKey);button.setAttribute('aria-pressed','true');sendDriveInput();};
  button.onpointerup=button.onpointercancel=button.onlostpointercapture=()=>{driveKeys.delete(button.dataset.driveKey);button.setAttribute('aria-pressed','false');if(runtime)sendDriveInput();};
}
const pointers = new Map(); let lastPinch=0;
canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId);pointers.set(e.pointerId,[e.clientX,e.clientY]);};
canvas.onpointerup=canvas.onpointercancel=canvas.onlostpointercapture=e=>{pointers.delete(e.pointerId);lastPinch=0;};
canvas.onpointermove=e=>{
  const old=pointers.get(e.pointerId);if(!old||!runtime)return;
  const dx=e.clientX-old[0],dy=e.clientY-old[1];pointers.set(e.pointerId,[e.clientX,e.clientY]);
  if(pointers.size===2) {
    const [a,b]=[...pointers.values()];const span=Math.hypot(a[0]-b[0],a[1]-b[1]);
    if(lastPinch>0)distance*=lastPinch/Math.max(1,span);lastPinch=span;
  } else if(e.shiftKey) {
    const scale=distance*.0015;
    target[0]-=dx*Math.cos(yaw)*scale;target[2]+=dx*Math.sin(yaw)*scale;target[1]+=dy*scale;
  } else {yaw-=dx*.006;pitch=Math.max(-1.4,Math.min(1.4,pitch+dy*.006));}
  distance=Math.max(.5,Math.min(1800,distance));camera();
};
canvas.addEventListener('wheel',e=>{e.preventDefault();if(!runtime)return;distance=Math.max(.5,Math.min(1800,distance*Math.exp(e.deltaY*.001)));camera();},{passive:false});
let previous=performance.now();
function animate(now) {
  if(runtime&&auto&&view!=='drive'&&!document.hidden) {yaw+=(Math.min(now-previous,50)/1000)*.25;camera();}
  previous=now;requestAnimationFrame(animate);
}
requestAnimationFrame(animate);
(async()=>{
  runtime = await createRedline({canvas,print:console.log,printErr:console.error,onAbort:reason=>fail(new Error(String(reason)))});
  resize();if(!runtime._rl_init())throw new Error('WebGL 2 or shader initialization failed');
  const response=await fetch('assets/scene.json');if(!response.ok)throw new Error('Scene manifest missing. Run the asset build step.');
  scene=await response.json();if(scene.version!==2)throw new Error('Unsupported asset bundle version');
  const keys=Object.keys(scene.meshes);total=scene.textures.length+keys.length+1;
  const runtimeData=await fetchFile("assets/runtime.rlbin");
  if(!withBytes(runtimeData,ptr=>runtime._rl_mount_runtime(ptr,runtimeData.byteLength)))
    throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
  const roadSpans=runtime._rl_open_road_world();
  if(roadSpans<0)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
  $('probe').max=String(roadSpans-1.5);
  $("definitions").textContent=runtime._rl_definition_count();$("indexed").textContent=runtime._rl_asset_count().toLocaleString();
  const textureIds=[];
  const textureData=await parallel(scene.textures,t=>fetchFile('assets/'+t.file));
  for(const [i,t] of scene.textures.entries()) {
    if(textureData[i].byteLength!==t.width*t.height*4)throw new Error('Invalid texture payload: '+t.name);
    const id=withBytes(textureData[i],ptr=>runtime._rl_texture(t.width,t.height,ptr));
    if(id<0)throw new Error('Texture upload failed: '+t.name);textureIds[t.id]=id;
  }
  const meshData=await parallel(keys,key=>fetchFile('assets/'+scene.meshes[key].file));
  const meshIds={};
  for(const [i,key] of keys.entries()) {
    if(meshData[i].byteLength%40)throw new Error('Invalid mesh payload: '+key);
    const id=withBytes(meshData[i],ptr=>runtime._rl_mesh(ptr,meshData[i].byteLength/40));
    if(id<0)throw new Error('Mesh upload failed: '+key);meshIds[key]=id;
  }
  function instances(objects,id) {
    for(const [objectIndex,obj] of objects.entries()) {
      const transform=new Float32Array([...obj.pos,...obj.rotation,...obj.scale]);
      withBytes(transform.buffer,ptr=>{
        for(const group of scene.meshes[obj.mesh].groups) {
          const tex=group.texture<0?-1:textureIds[group.texture];
          const light=group.light<0?-1:textureIds[group.light];
          if(!runtime._rl_draw(meshIds[obj.mesh],group.start,group.count,tex,light,group.flags,id,ptr))throw new Error('Invalid scene draw');
          runtime._rl_last_draw_map(obj.mapObject??-1);
          runtime._rl_last_draw_part(id<3&&objectIndex>=objects.length-4?objectIndex-(objects.length-4):-1);
        }
      });
    }
  }
  scene.cars.forEach((c,i)=>instances(c.objects,i));instances(scene.track.objects,100);
  for(const [i,c] of scene.cars.entries()) {$('car').add(new Option(c.name,String(i)));$('opponent').add(new Option('AI · '+c.name,String(i)));}
  for(const id of ['studio','city','drive','car','reset','rotate'])$(id).disabled=false;
  $('checked').textContent=Object.values(scene.validation).reduce((a,b)=>a+b,0).toLocaleString();
  $('size').textContent=(bytes/1048576).toFixed(1)+' MiB';
  $('status').textContent='Ready · Original assets / WASM renderer';$('progress').hidden=true;
  selectView('studio');window.redlinePreview={runtime,scene};
  const params=new URLSearchParams(location.search);
  if(['-1','0','1','2'].includes(params.get('opponent')))$('opponent').value=params.get('opponent');
  if(params.get('demo')==='1')$('driver').value='1';
  if(params.get('race')==='1')startDrive();
  setInterval(()=>{
    if(view!=='drive')return;const state=driveState();if(!state)return;window.redlineDrive=state;
    $('speed').textContent=Math.round(state[3])+' km/h';$('rpm').textContent=Math.round(state[4]).toLocaleString()+' rpm';
    $('gear').textContent=state[5]===0?'N':state[5]===-1?'R':String(Math.round(state[5]));
    $('wheelContacts').textContent=Math.round(state[7])+' / 4';$('countdown').textContent=state[11]?'Paused':state[12]>0?state[12].toFixed(1)+' s':'Go';
    const racePtr=runtime._rl_race_state()/4;
    const race=Array.from(runtime.HEAPF32.subarray(racePtr,racePtr+20));window.redlineRace=race;
    const clock=seconds=>{const hundredths=Math.round(Math.max(0,seconds)*100);return Math.floor(hundredths/6000)+':'+String(Math.floor(hundredths/100)%60).padStart(2,'0')+'.'+String(hundredths%100).padStart(2,'0');};
    $('racePosition').textContent=race[13]+' / '+race[12];
    $('opponentState').textContent=race[12]<2?'None':race[17]?'Finished':Math.round(race[16])+' km/h · lap '+race[18];
    $('lap').textContent=race[0]+' / '+race[1];$('raceTime').textContent=clock(race[6]);
    $('lapTime').textContent=clock(race[7]);$('bestLap').textContent=race[9]?clock(race[9]):'—';
    $('checkpoint').textContent=(race[3]+1)+' / '+race[11];$('solidCount').textContent=String(race[10]);
    if(race[4])$('countdown').textContent='Finished';
    $('raceResult').hidden=!race[4]&&!race[5]&&race[14]!==1;
    $('raceResult').textContent=race[4]?(race[5]?'Finished · disqualified':'Finished '+(race[12]>1?'· '+race[13]+'/'+race[12]+' ':'')+'· '+clock(race[6]))+' · R to race again': race[5]?'Protected object hit · disqualified':'Opponent finished · keep racing';
    const fault=runtime.UTF8ToString(runtime._rl_drive_fault());if(fault&&!driveFaultReported){driveFaultReported=true;fail(new Error(fault));}
  },100);
  let last=runtime._rl_frames(),stamp=performance.now();
  setInterval(()=>{const now=performance.now(),frame=runtime._rl_frames();$('fps').textContent=Math.round(1000*(frame-last)/(now-stamp))+' fps';last=frame;stamp=now;},1000);
})().catch(fail);
