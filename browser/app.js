'use strict';
const $ = id => document.getElementById(id);
const canvas = $('canvas');
const loadProfile=new RedlineLoadProfile();window.redlineLoading=loadProfile;let packageBridge=null,basePackageSHA='';
$('useLocalBase').onclick=async()=>{try{if(!basePackageSHA)throw new Error('Wait for the asset manifest to load first');$('baseCacheStatus').textContent='Reading and verifying local base package…';await RedlinePackages.importBase($('basePackageFile').files[0],basePackageSHA,loadProfile);const next=new URL(location.href);next.searchParams.set('packages','1');location.href=next.href;}catch(e){$('baseCacheStatus').textContent=e.message;}};
$('clearBaseCache').onclick=async()=>{try{await RedlinePackages.clearBase(basePackageSHA);$('baseCacheStatus').textContent='Base cache cleared. Next reload will fetch the archive again.';}catch(e){$('baseCacheStatus').textContent=e.message;}};
$('downloadLoadProfile').onclick=()=>loadProfile.download();
$('clearPlugins').onclick=()=>changePlugins([],true).catch(e=>$('pluginStatus').textContent=e.message);
$('applyPlugins').onclick=async()=>{try{const files=Array.from($('pluginFiles').files);if(!files.length)throw new Error('Select one or more .redplug files first');await changePlugins(files,true);}catch(e){$('pluginStatus').textContent=e.message;}};
let runtime, scene, view = 'studio', car = 0, track = 0, auto = false, driveFaultReported = false;
let switchingTrack=false, ensureTrack=null, localProfile=null, lapCapture=null, sound=null, ensurePaint=null, ensureEnvironment=null;
let environment=0,startingDrive=false,menuReplay=false;
let profileStorageKey=RedlineProfile.KEY,menuPrefsKey='redline.browser.menu-options.v1';
let progressKey='',progressWritable=true,lastProgress='';
let lastGhostGeneration=-1,ghostStatus='';
function ghostKey(){return profileStorageKey+':'+scene.source_sha256+':'+RedlineProfile.RULESET+':'+localProfile.key(currentSettings());}
function captureGhost(){if(!runtime||runtime._rl_session_kind()!==1)return;const generation=runtime._rl_ghost_generation();if(generation===lastGhostGeneration)return;lastGhostGeneration=generation;const n=runtime._rl_ghost_size(),p=runtime._rl_ghost_bytes();if(!n||!p)return;const bytes=runtime.HEAPU8.slice(p,p+n),key=ghostKey();RedlinePackages.saveGhost(key,bytes).catch(()=>{ghostStatus='Ghost is session-only · storage unavailable';updateProfilePanel();});}
let menuGrid=null,menuSession=false,menuPaint=[0,0],menuRequestBusy=false,menuLastRequest=0,menuAudioAttempted=false,menuPrefsWritable=true;
const dropDialog=$('packageDropConfirm');let importModal=false;
dropDialog.addEventListener('keydown',e=>e.stopPropagation());dropDialog.addEventListener('keyup',e=>e.stopPropagation());
function confirmPluginRace(files){return new Promise((resolve,reject)=>{importModal=true;$('packageDropFiles').textContent=files.map(f=>f.name).join(', ')||'Remove all plug-ins';let accepted=false;dropDialog.onclose=()=>{importModal=false;resolve(accepted);canvas.focus();};$('acceptPackageDrop').onclick=()=>{accepted=true;dropDialog.close();};$('cancelPackageDrop').onclick=()=>dropDialog.close();try{dropDialog.showModal();}catch(error){importModal=false;reject(error);}});}
let packageChanging=false,sessionReady=false,sessionLoading=true,monitorsStarted=false,activePlugins=[],sessionGeneration=0;
const fileDrop=RedlineDrop.attach({install:files=>changePlugins(files,false),onStatus:message=>$('pluginStatus').textContent=message});
async function changePlugins(files,replace){
 if(packageChanging||fileDrop.busy&&replace)throw new Error('Another plug-in import is in progress.');
 if(!sessionReady&&(sessionLoading||!replace||!runtime||!basePackageSHA))throw new Error('Wait for the game to finish loading first.');
 packageChanging=true;
 try{
  await RedlinePackages.validate(files);
  // Settle in-flight handoffs before testing whether this import ends a race.
  importModal=true;document.body.inert=true;trackControls(true);
  if(bindingCapture)finishBinding('Escape');
  while(menuRequestBusy||startingDrive||switchingTrack)await new Promise(r=>setTimeout(r,20));
  if(view==='drive'){document.body.inert=false;pauseDrive(true);if(!await confirmPluginRace(files))return false;importModal=true;document.body.inert=true;}
  await menuTick(true); // Flush the old namespace's progress/options before switching.
  const previous=activePlugins;
  await RedlinePackages.activate(files,replace,async next=>{
   try{await loadProfile.async('in-page package activation',()=>remountSession(next));}catch(error){
    try{await remountSession(previous);}catch(recovery){fail(new Error('Plug-in activation and recovery failed: '+recovery.message));}
    throw error;
   }
  });
  $('pluginFiles').value='';return true;
 }finally{packageChanging=false;importModal=false;document.body.inert=false;trackControls(menuSession);canvas.focus();}
}
async function remountSession(plugins){
 sessionReady=false;menuSession=false;sound?.stop();clearDriveInput();runtime._rl_packages_stop();
 while(runtime._rl_menu_status()===1||runtime._rl_menu_status()===2)await new Promise(r=>setTimeout(r,20));
 if(!runtime._rl_packages_reset())throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
 document.body.classList.remove('showBrowserTools');
 view='studio';auto=false;localProfile=null;lapCapture=null;packageBridge=null;
 profileStorageKey=RedlineProfile.KEY;menuPrefsKey='redline.browser.menu-options.v1';
 progressWritable=menuPrefsWritable=bindingsWritable=true;lastProgress=lastMenuPrefs='';menuLastRequest=0;lastGhostGeneration=-1;ghostStatus='';menuGrid=null;menuReplay=false;menuPaint=[0,0];
 for(const id of ['car','track','environment','opponentCount'])$(id).replaceChildren();
 $('opponent').replaceChildren(new Option('No opponent','-1'));
 $('error').textContent='';$('progress').hidden=false;
 delete window.redlineDrive;delete window.redlineRace;
 await loadSession(plugins);
}

let yaw = .7, pitch = .25, distance = 7, target = [0,.65,0], bytes = 0, loaded = 0, total = 1;
function fail(error) {
  if(view==='drive'&&runtime){clearDriveInput();runtime._rl_drive_pause(1);}
  if(menuSession)document.body.classList.add('showBrowserTools');
  console.error(error); $('status').textContent = window.redlinePreview?'Preview stopped after an error':'Preview could not start';
  $('error').textContent = error.message || String(error); $('progress').hidden = true;
}
function resize() {
  const r = canvas.getBoundingClientRect(), dpr = Math.min(devicePixelRatio || 1, 2);
  canvas.width = Math.max(1, Math.round(r.width*dpr)); canvas.height = Math.max(1, Math.round(r.height*dpr));
}
new ResizeObserver(resize).observe(canvas);
canvas.addEventListener('webglcontextlost', event => {event.preventDefault(); fail(new Error('Graphics context lost. Reload this page to rebuild GPU resources.'));});
async function fetchFile(url,signal) {
  const started=performance.now();const response = await fetch(url,{signal,cache:'no-cache'});const headers=performance.now();
  if (!response.ok) throw new Error(`Missing asset: ${url} (${response.status})`);
  let data;
  if(url.endsWith('/data.redplug')&&response.body){
    const [body,monitor]=response.body.tee(),reader=monitor.getReader();const expected=Number(response.headers.get('Content-Length'))||0;let received=0,lastPaint=0;
    const watch=async()=>{try{while(true){const {done,value}=await reader.read();if(done)break;received+=value.byteLength;const now=performance.now();if(now-lastPaint>200){lastPaint=now;$('status').textContent=`Reading original package over HTTP: ${(received/1048576).toFixed(1)}${expected?' / '+(expected/1048576).toFixed(1):''} MiB`;if(expected)$('progress').value=Math.min(100,100*received/expected);}}}finally{reader.releaseLock();}};
    [data]=await Promise.all([new Response(body).arrayBuffer(),watch()]);
  }else data=await response.arrayBuffer();
  loadProfile.add('HTTP fetch/body (overlapping)',performance.now()-started,data.byteLength);if(loadProfile.files.length<4096)loadProfile.files.push({url,bytes:data.byteLength,headersMs:headers-started,bodyMs:performance.now()-headers});
  if(signal?.aborted)throw new DOMException('Track load canceled','AbortError');
  bytes += data.byteLength; loaded++;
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
  const started=performance.now();const ptr=runtime._malloc(data.byteLength || 1);
  if(!ptr)throw new Error('WebAssembly memory allocation failed');
  try {runtime.HEAPU8.set(new Uint8Array(data),ptr);loadProfile.add('Wasm allocation/copy',performance.now()-started,data.byteLength);return fn(ptr);} finally {runtime._free(ptr);}
}
let inputBindings=null,bindingCapture=null,bindingsKey='',bindingsWritable=true,lastPadButtons=[];
function refreshBindings(){const p=runtime._rl_bindings()/4;inputBindings=Array.from({length:26},(_,i)=>({key:runtime.HEAP32[p+i*2],pad:runtime.HEAP32[p+i*2+1],name:runtime.UTF8ToString(runtime._rl_binding_name(i))}));}
function finishBinding(code){const capture=bindingCapture;if(!capture)return;const data=new TextEncoder().encode(code+'\0');withBytes(data.buffer,p=>runtime._rl_binding_capture(capture.action,p));bindingCapture=null;refreshBindings();if(bindingsWritable)try{localStorage.setItem(bindingsKey,JSON.stringify({version:1,bindings:inputBindings}));}catch{bindingsWritable=false;}capture.resolve();}
function currentGrid(){
 if(menuSession&&menuGrid&&!menuReplay)return menuGrid;
 const opponent=Number($('opponent').value),count=opponent<0?0:Number($('opponentCount').value);
 return [[car,menuSession?menuPaint[0]:0],...Array.from({length:count},()=>[opponent,menuSession?menuPaint[1]:0])];
}
function currentSettings(){
  const grid=currentGrid(),opponents=grid.slice(1).map(([id])=>scene.cars[id].source),opponent=grid[1]?.[0]??-1;
  return {car:scene.cars[car].source,track:scene.tracks[track].source,laps:Number($('laps').value),
    reverse:$('direction').value==='1',demo:$('driver').value==='1',opponent:scene.cars[opponent]?.source??null,...(Number($('gameMode').value)?{mode:Number($('gameMode').value)}:{}),...(opponents.length>1?{opponents}:{}),environment:scene.environments?.[environment]?.source||'daylight.env'};
}
function updateProfilePanel(){
  if(!localProfile||!scene)return;
  const selected=currentSettings(),best=localProfile.best(selected);
  $('personalBestScope').textContent=scene.track.name+' · '+scene.cars[car].name+' · '+(selected.reverse?'Reverse':'Normal')+' · '+(selected.opponent?'Opponent setup':'Solo')+' · '+['Simulation','Arcade','Turbo Arcade','Strict'][selected.mode||0]+' · '+(scene.environments?.[environment]?.name||'Daylight');
  $('personalBest').textContent=best?RedlineProfile.formatFrames(best.frames):'—';
  const notices={ready:'Local saving ready',saved:'Saved on this browser',unavailable:'Session only · browser storage unavailable',
    incompatible:'Session only · incompatible/corrupt save left untouched',cleared:'Local saves cleared · current race unchanged',
    'clear-failed':'Session cleared · stored data could not be removed'};
  $('saveStatus').textContent=notices[localProfile.status]+(ghostStatus?' · '+ghostStatus:'');
}
function saveSelections(){if(localProfile){localProfile.setSettings(currentSettings());updateProfilePanel();}}
function skipPastLaps(){
  const ptr=runtime?._rl_race_state();if(lapCapture&&ptr)lapCapture.seen=Math.max(0,Math.floor(runtime.HEAPF32[ptr/4+2]));
}
function captureLaps(race){
  if([2,3].includes(runtime._rl_session_kind()))return;
  if(race[1]===-1){if(!localProfile||!lapCapture)return;if(race[2]>lapCapture.seen){const frames=runtime._rl_record_lap_frames(race[2]);if(localProfile.recordLap(lapCapture.settings,frames,{ai:race[15]!==0,disqualified:race[5]!==0}))updateProfilePanel();lapCapture.seen=race[2];}return;}
  if(!localProfile||!lapCapture||!Number.isInteger(race[2])||race[2]<lapCapture.seen||race[2]>100||!Number.isInteger(race[1])||race[2]>race[1])return;
  let changed=false;
  for(let lap=lapCapture.seen+1;lap<=race[2];lap++){
    const frames=runtime._rl_record_lap_frames(lap);
    if(localProfile.recordLap(lapCapture.settings,frames,{ai:race[15]!==0,disqualified:race[5]!==0}))changed=true;
  }
  lapCapture.seen=race[2];if(changed)updateProfilePanel();
}
$('clearSaves').onclick=()=>{
  if(!localProfile)return;
  const wasPaused=view!=='drive'||Boolean(driveState()?.[11]);if(view==='drive')pauseDrive(true);
  if(confirm('Clear Redline settings, personal-best laps and saved ghosts on this browser? Challenge progress is unchanged. The current race will continue.')){
    localProfile.clear();runtime._rl_ghost_clear();RedlinePackages.clearGhosts(profileStorageKey).catch(()=>{ghostStatus='Saved ghost removal unavailable';updateProfilePanel();});skipPastLaps();updateProfilePanel();
  }
  if(view==='drive'&&!wasPaused&&!document.hidden)pauseDrive(false);
};
window.addEventListener('storage',event=>{
  if(localProfile&&(event.key===profileStorageKey||event.key===null)){localProfile.reload();if(event.newValue===null)skipPastLaps();updateProfilePanel();}
});
function camera() {
  runtime._rl_camera(view==='drive'?101:view==='city'?100:car,yaw,pitch,distance,...target);
}
function reset() {
  if(view==='drive') {yaw=0;pitch=.25;distance=$('opponent').value==='-1'?11:16;target=[0,0,0];}
  else if(view==='city') {yaw=.85;pitch=.6;distance=scene.track.distance;target=[...scene.track.center];}
  else {yaw=.7;pitch=.25;distance=7;target=[0,.65,0];}
  camera();
}
function selectView(next) {
  if(view==='drive'&&next!=='drive'){captureGhost();const ptr=runtime._rl_race_state();if(ptr)captureLaps(Array.from(runtime.HEAPF32.subarray(ptr/4,ptr/4+21)));clearDriveInput();runtime._rl_drive_stop();}
  view=next; $('studio').setAttribute('aria-pressed',String(view==='studio'));
  $('city').setAttribute('aria-pressed',String(view==='city'));
  $('drive').setAttribute('aria-pressed',String(view==='drive'));
  $('car').disabled=view==='city';
  $('rotate').disabled=view==='drive';
  $('driving').hidden=view!=='drive';canvas.parentElement.classList.toggle('originalRace',view==='drive');
  if(view!=='drive'){sound?.stop();}
  for(const button of document.querySelectorAll('[data-drive-key],[data-control-action]'))button.disabled=view==='drive'&&$('driver').value==='1';
  $('caption').textContent=view==='drive'?($('driver').value==='1'?'Watching original AI · R reset · P pause · M sound · Drag camera':'W/A/S/D · Space handbrake · R reset · P pause · M sound · Drag camera'):'Drag to orbit · Scroll / pinch to zoom · Shift-drag to pan';
  if(view==='drive'&&menuReplay)$('caption').textContent='Original recorded replay · Esc return · P pause · R restart · Drag camera';
  $('contact').hidden=view!=='city';
  $('title').textContent=view==='city'?scene.track.name:view==='drive'?scene.cars[car].name+($('driver').value==='1'?' · AI demo':$('opponent').value==='-1'?' · solo race':' · race'):scene.cars[car].name;
  if(view==='drive'&&$('direction').value==='1')$('title').textContent+=' · Reverse';
  $('sceneLabel').textContent=view==='city'?'Original track geometry':view==='drive'?'Original physics · 75 Hz':'Original vehicle geometry';
  $('status').textContent=view==='drive'?'Original physics · AI + scenery + race rules':'Ready · Original assets / WASM renderer';
  if(view==='drive'&&menuReplay){$('sceneLabel').textContent='Original recorded replay · 75 Hz';$('title').textContent=scene.cars[car].name+' · replay';}
  $('mass').textContent=Math.round(runtime._rl_car_value(car,0)).toLocaleString()+' kg';
  $('power').textContent=Math.round(runtime._rl_car_value(car,1)/1000)+' kW';
  reset();
  if(view==='city')updateProbe(false);
  updateProfilePanel();
}
$('originalMenu').onclick=openOriginalMenu;
$('browserTools').onclick=()=>document.body.classList.toggle('showBrowserTools');
$('studio').onclick=()=>{if(!switchingTrack)selectView('studio');};$('city').onclick=()=>{if(!switchingTrack)selectView('city');};
$('track').onchange=()=>switchTrack(Number($('track').value));
$('car').onchange=async()=>{car=Number($('car').value);if(view==='drive')startDrive();else{try{trackControls(true);await ensurePaint(car,0);selectView('studio');saveSelections();}catch(e){fail(e);}finally{trackControls(menuSession);}}};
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
const driveKeys=new Set();let touchMask=0,padMask=0,padLast={},padConnected=false,padAwaitRelease=false,padNav={};
function sendDriveInput(){
  runtime._rl_control_buttons(RedlineInput.keyboard(driveKeys,inputBindings)|padMask|touchMask);
  for(const [code,key] of [['ArrowUp',1],['ArrowDown',2],['ArrowLeft',3],['ArrowRight',4],['Space',5]])runtime._rl_interface_held(key,(driveKeys.has(code)||(code==='Space'&&((padMask|touchMask)&(1<<4)))||padNav[code]||(code!=='Space'&&(touchMask&(1<<(key-1)))))?1:0);
}
function clearDriveInput(){driveKeys.clear();touchMask=0;padMask=0;padNav={};if(runtime)runtime._rl_control_clear();document.querySelectorAll('[data-drive-key],[data-control-action]').forEach(button=>button.setAttribute('aria-pressed','false'));}
function pollGamepad(){
  if(importModal)return;
  if(!runtime||!scene)return;const devices=navigator.getGamepads?.()||[],device=Array.from(devices).find(p=>p?.connected&&p.mapping==='standard'),p=RedlineInput.pad(device,inputBindings);
  const raw=device?device.buttons.map(b=>b.pressed||b.value>.5):[];
  if(bindingCapture){const pressed=(!document.hidden&&document.hasFocus())?raw.findIndex((down,i)=>down&&!lastPadButtons[i]):-1;if(pressed>=0)finishBinding('Gamepad:'+pressed);lastPadButtons=raw;padLast=p;return;}lastPadButtons=raw;
  if(view==='menu'&&!document.hidden&&document.hasFocus()){
    const actions={accept:6,cancel:8,up:1,down:2,left:3,right:4};for(const [name,key] of Object.entries(actions))if(p[name]&&!padLast[name]){runtime._rl_menu_input(key,0,1);runtime._rl_menu_input(key,0,0);}
  }else if(view==='drive'){
    if(document.hidden||!document.hasFocus()){padAwaitRelease=true;padNav={};padMask=0;runtime._rl_control_clear();padLast=p;padConnected=!!device;return;}
    padNav={ArrowUp:p.up,ArrowDown:p.down,ArrowLeft:p.left,ArrowRight:p.right};
    if(padAwaitRelease&&!device?.buttons.some(b=>b.pressed||b.value>.02))padAwaitRelease=false;
    if(runtime._rl_ui_menu_mode()){
      for(const [name,code] of [['up','ArrowUp'],['down','ArrowDown'],['accept','Enter'],['cancel','Escape']])if(p[name]&&!padLast[name]){originalUIKey(code,true);if(view==='drive')originalUIKey(code,false);padAwaitRelease=true;}
      padMask=0;padLast=p;padConnected=!!device;return;
    }
    const state=driveState(),allowed=!document.hidden&&document.hasFocus()&&!startingDrive;
    if(p.pause&&!padLast.pause&&allowed)pauseDrive(!state?.[11]);
    const active=allowed&&!padAwaitRelease&&!driveState()?.[11]&&!runtime._rl_ui_menu_mode();
    if(active&&device){padMask=p.mask;if((padMask&(1<<11))&&!(padLast.mask&(1<<11)))runtime._rl_original_camera(1);runtime._rl_control_axes(p.steer,p.gas-p.brake,p.gas,p.brake,1);sendDriveInput();}
    else if(padMask){padMask=0;runtime._rl_control_clear();}
    if(padConnected&&!device){padMask=0;runtime._rl_control_clear();sendDriveInput();}
  }
  padConnected=!!device;padLast=p;
}
function driveState(){const ptr=runtime._rl_drive_state();return ptr?Array.from(runtime.HEAPF32.subarray(ptr/4,ptr/4+14)):null;}
function pauseDrive(paused){if(view!=='drive'||(!paused&&runtime._rl_ui_menu_mode()))return;clearDriveInput();runtime._rl_drive_pause(paused?1:0);if(paused){sound?.stop();runtime._rl_sound_events_clear();}$('pauseDrive').textContent=paused?'Resume · P':'Pause · P';}
async function startDrive(){
  if(switchingTrack||startingDrive)return false;
  startingDrive=true;if(view==='drive')pauseDrive(true);trackControls(true);
  try{
  const grid=currentGrid();for(const [id,color] of grid)await ensurePaint(id,color);await ensureTrack(track);await ensureEnvironment(track,environment);
  runtime._rl_drive_stop();if(!runtime._rl_environment_select(environment))throw new Error('Invalid environment selection');
  clearDriveInput();driveFaultReported=false;$('error').textContent='';auto=false;$('rotate').setAttribute('aria-pressed','false');
  runtime._rl_race_colors(menuSession?menuPaint[0]:0,menuSession?menuPaint[1]:0);
  if(!(menuReplay?runtime._rl_replay_start():withBytes(new Int32Array(grid.flat()).buffer,p=>runtime._rl_race_start_grid(p,grid.length,Number($('laps').value),Number($('driver').value),Number($('direction').value),Number($('gameMode').value))))){fail(new Error(runtime.UTF8ToString(runtime._rl_runtime_error())));return false;}
  if(menuSession&&!menuReplay){runtime._rl_menu_apply();if(runtime._rl_session_kind()===1){const best=localProfile.best(currentSettings());runtime._rl_local_record(best?.frames||0);}}
  if(runtime._rl_session_kind()===1){lastGhostGeneration=runtime._rl_ghost_generation();ghostStatus='';try{const bytes=await RedlinePackages.loadGhost(ghostKey());if(bytes&&!withBytes(bytes,p=>runtime._rl_ghost_import(p,bytes.byteLength)))ghostStatus='Saved ghost unavailable for this setup';}catch{ghostStatus='Ghost is session-only · storage unavailable';}}
  sound?.session(grid.map(([id])=>id));
  lapCapture={settings:currentSettings(),seen:0};if(!menuSession)saveSelections();
  selectView('drive');runtime._rl_original_camera(1);if(new URLSearchParams(location.search).get('manual')==='1')runtime._rl_transmission(0);$('pauseDrive').textContent='Pause · P';canvas.focus();
  if(document.hidden)pauseDrive(true);
  return true;
  }catch(e){fail(e);return false;}finally{startingDrive=false;trackControls(menuSession);}
}
function trackControls(busy){
  for(const id of ['environment','track','studio','city','drive','car','laps','direction','gameMode','opponent','opponentCount','driver','clearSaves','restartDrive','pauseDrive','reset','rotate','probe','focusProbe'])$(id).disabled=busy;
  for(const button of document.querySelectorAll('[data-drive-key],[data-control-action]'))button.disabled=busy||(view==='drive'&&$('driver').value==='1');
  if(!busy){$('car').disabled=view==='city';$('rotate').disabled=view==='drive';}
}
function trackProbe(spans){
  $('probe').max=String(spans-1.5);$('probe').value=String(Math.min(scene.track.probe,spans-1.5));
}
async function switchTrack(next){
  if(switchingTrack||next===track){$('track').value=String(track);return;}
  if(!ensureTrack||!Number.isInteger(next)||!scene.tracks[next])return;
  const previous=track,previousView=view,wasPaused=view==='drive'?Boolean(driveState()?.[11]):true;
  switchingTrack=true;trackControls(true);clearDriveInput();
  if(view==='drive')pauseDrive(true);
  $('progress').hidden=false;$('error').textContent='';
  let committed=false;
  try{
    await ensureTrack(next);await ensureEnvironment(next,environment);
    const spans=runtime._rl_select_track(next);
    if(spans<0)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
    track=next;scene.track=scene.tracks[track];$('track').value=String(track);trackProbe(spans);committed=true;
  }catch(error){
    $('track').value=String(previous);
    $('error').textContent='Track load failed; previous track retained. '+error.message;
  }finally{
    switchingTrack=false;trackControls(false);$('progress').hidden=true;$('size').textContent=(bytes/1048576).toFixed(1)+' MiB';
  }
  if(committed){if(previousView==='drive')startDrive();else{selectView(previousView);saveSelections();}}
  else{
    $('status').textContent='Track unchanged · select again to retry';
    if(previousView==='drive'&&!wasPaused&&!document.hidden&&document.hasFocus())pauseDrive(false);
  }
}
$('environment').onchange=async()=>{const previous=environment;environment=Number($('environment').value);if(view==='drive'){if(!await startDrive()){environment=previous;$('environment').value=String(previous);}return;}try{trackControls(true);await ensureEnvironment(track,environment);if(!runtime._rl_environment_select(environment))throw new Error('Environment switch unavailable');const spans=runtime._rl_select_track(track);if(spans<0)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));trackProbe(spans);saveSelections();}catch(e){environment=previous;runtime._rl_environment_select(previous);$('environment').value=String(previous);fail(e);}finally{trackControls(menuSession);$('progress').hidden=true;if(!$('error').textContent)$('status').textContent='Ready · '+(scene.activeEnvironment?.name||'Daylight');}};
$('drive').onclick=startDrive;
const presentationControls=[['particlesEnabled','_rl_particles_enable'],['lightingEnabled','_rl_lighting_enable'],['shadowsEnabled','_rl_shadows_enable'],['tracksEnabled','_rl_tracks_enable']];
for(const [id,method] of presentationControls)$(id).onchange=()=>runtime?.[method]($(id).checked?1:0);
$('soundToggle').onclick=async()=>{if(sound){await sound.toggle();soundLabels();}};
$('soundVolume').oninput=()=>{const v=Number($('soundVolume').value)/100;sound?.setVolume(v);if(menuSession)runtime._rl_menu_set_pref(3,v);};
function soundLabels(){if(sound){$('soundStatus').textContent=sound.status;$('soundToggle').textContent=sound.enabled?(sound.context?.state==='running'?'Mute sound':'Resume sound'):'Enable sound';}}
$('restartDrive').onclick=startDrive;
for(const id of ['laps','direction','gameMode','opponent','opponentCount','driver'])$(id).onchange=()=>{if(view==='drive')startDrive();else saveSelections();};
$('pauseDrive').onclick=()=>{const state=driveState();pauseDrive(!state?.[11]);};
const uiKeyCodes={Escape:8,ArrowUp:1,ArrowDown:2,Enter:6,NumpadEnter:7};
const uiKeysHeld=new Set();
const inputEvents=[];
// Keep a bounded, local-only trace: browser delivery versus native queue consumption.
// This is shown only in Browser tools, never in the original game UI.
function traceInput(event){
  inputEvents.push(`${event.type} key=${JSON.stringify(event.key)} code=${JSON.stringify(event.code)} view=${view} target=${event.target?.id||event.target?.tagName} repeat=${event.repeat}`);
  if(inputEvents.length>12)inputEvents.shift();
}
window.addEventListener('keydown',traceInput,true);
window.addEventListener('keyup',traceInput,true);

function originalUIKey(code,down){
  const action=runtime._rl_ui_key(uiKeyCodes[code],down?1:0);
  if(action===1){selectView('studio');if(menuSession){runtime._rl_menu_race_end();showMenuView();}}else if(action===4)startDrive();
  else{const paused=Boolean(driveState()?.[11]);if(paused){sound?.stop();runtime._rl_sound_events_clear();}$('pauseDrive').textContent=paused?'Resume · P':'Pause · P';}
}
window.addEventListener('keydown',event=>{
  if(importModal)return;
  if(bindingCapture){event.preventDefault();if(!event.repeat&&event.code!=='F2')finishBinding(event.code);return;}
  if(event.code==='F2'&&!event.repeat){event.preventDefault();document.body.classList.toggle('showBrowserTools');return;}
  if(view==='menu'){event.preventDefault();if(!menuAudioAttempted){menuAudioAttempted=true;sound?.enable();}const keys={...uiKeyCodes,ArrowLeft:3,ArrowRight:4,Space:5,Backspace:10};runtime._rl_menu_input(keys[event.code]||0,event.key.length===1&&event.key.charCodeAt(0)<128?event.key.charCodeAt(0):0,1);return;}
  if(view!=='drive'||switchingTrack||/^(INPUT|SELECT)$/.test(event.target.tagName))return;
  const actionMask=RedlineInput.keyboard(new Set([event.code]),inputBindings);
  if(event.code==='Escape'||runtime._rl_ui_menu_mode()){event.preventDefault();clearDriveInput();if(uiKeyCodes[event.code]&&!event.repeat){uiKeysHeld.add(event.code);originalUIKey(event.code,true);}return;}
  if(actionMask){event.preventDefault();driveKeys.add(event.code);if(actionMask&(1<<11))runtime._rl_original_camera(1);sendDriveInput();}
  if(!event.repeat&&event.code==='KeyM'&&!actionMask){event.preventDefault();$('soundToggle').click();}
  if(!event.repeat&&event.code==='KeyR'&&!actionMask){event.preventDefault();startDrive();}
  if(!event.repeat&&(actionMask&(1<<12))){event.preventDefault();const state=driveState();pauseDrive(!state?.[11]);}
});
window.addEventListener('keyup',event=>{if(importModal)return;if(view==='menu'){const keys={...uiKeyCodes,ArrowLeft:3,ArrowRight:4,Space:5,Backspace:10};runtime._rl_menu_input(keys[event.code]||0,0,0);return;}if(uiKeysHeld.delete(event.code)&&runtime&&view==='drive')originalUIKey(event.code,false);if(driveKeys.delete(event.code)&&runtime)sendDriveInput();});
window.addEventListener('blur',()=>{if(runtime&&view==='menu')runtime._rl_menu_blur(1);if(runtime)for(const code of uiKeysHeld)runtime._rl_ui_key(uiKeyCodes[code],0);uiKeysHeld.clear();if(view==='drive')pauseDrive(true);});
window.addEventListener('focus',()=>{if(runtime&&view==='menu')runtime._rl_menu_blur(0);});
document.addEventListener('visibilitychange',()=>{if(runtime&&view==='menu')runtime._rl_menu_blur(document.hidden?1:0);if(document.hidden&&view==='drive')pauseDrive(true);});
for(const button of document.querySelectorAll('[data-drive-key],[data-control-action]')){
  button.style.touchAction='none';
  button.onpointerdown=event=>{event.preventDefault();button.setPointerCapture(event.pointerId);const action=button.dataset.controlAction===undefined?RedlineInput.keys[button.dataset.driveKey]:Number(button.dataset.controlAction);touchMask|=1<<action;if(action===11)runtime._rl_original_camera(1);button.setAttribute('aria-pressed','true');sendDriveInput();};
  button.onpointerup=button.onpointercancel=button.onlostpointercapture=()=>{const action=button.dataset.controlAction===undefined?RedlineInput.keys[button.dataset.driveKey]:Number(button.dataset.controlAction);touchMask&=~(1<<action);button.setAttribute('aria-pressed','false');if(runtime)sendDriveInput();};
}
const pointers = new Map(); let lastPinch=0;
canvas.onpointerdown=e=>{if(view==='menu'){canvas.focus();if(!menuAudioAttempted){menuAudioAttempted=true;sound?.enable();}return;}canvas.setPointerCapture(e.pointerId);pointers.set(e.pointerId,[e.clientX,e.clientY]);};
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
  pollGamepad();previous=now;requestAnimationFrame(animate);
}
requestAnimationFrame(animate);
async function loadSession(selectedPlugins=null){
  const first=selectedPlugins===null;
  if(first)runtime = await loadProfile.async('Wasm fetch/compile/instantiate',()=>createRedline({locateFile:(path,prefix)=>prefix+path+'?v=jpeg30',canvas,print:console.log,printErr:console.error,onAbort:reason=>fail(new Error(String(reason)))}));
  loadProfile.nativeDecode=()=>{const p=runtime._rl_package_decode_stats()/8,a=Array.from(runtime.HEAPF64.subarray(p,p+4));return {entries:a[0],decompressionMs:a[1],decodedBytes:a[2],packedBytes:a[3]};};
  loadProfile.memory=()=>({wasmHeapCapacityBytes:runtime.HEAPU8.byteLength,jsHeapUsedBytes:performance.memory?.usedJSHeapSize});
  loadProfile.nativeTextures=()=>{const p=runtime._rl_texture_load_stats()/8,a=Array.from(runtime.HEAPF64.subarray(p,p+5));return {compressedLevels:a[0],rgbaLevels:a[1],cpuDecodeMs:a[2],glSubmissionMs:a[3],submittedBytes:a[4]};};
  resize();if(first&&!loadProfile.sync('WebGL/shader initialization',()=>runtime._rl_init()))throw new Error('WebGL 2 or shader initialization failed');
  const response=await fetch('assets/scene.json',{cache:'no-cache'});if(!response.ok)throw new Error('Scene manifest missing. Run the asset build step.');
  scene=await response.json();basePackageSHA=scene.source_sha256;if(scene.version!==7)throw new Error('Unsupported asset bundle version');
  const params=new URLSearchParams(location.search);
  if(!first){for(const key of ['race','demo','diagnostics'])params.delete(key);params.set('packages','1');}
  const plugins=selectedPlugins??await loadProfile.async('IndexedDB plug-in reads',()=>RedlinePackages.stored());
  const packageMode=params.get('packages')!=='0'||plugins.length>0;
  if(packageMode){
    loadProfile.mode='original redplug';$('pluginStatus').textContent=plugins.length?plugins.map(f=>f.name).join(' → '):'Original base package · no plug-ins';
    const mount=(data,append)=>{if(!loadProfile.sync('package directory validation/mount',()=>withBytes(data,p=>runtime._rl_mount_redplug(p,data.byteLength,append))))throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));};
    mount(await RedlinePackages.loadBase(basePackageSHA,()=>fetchFile('assets/data.redplug'),loadProfile),0);$('baseCacheStatus').textContent=`Base archive: ${loadProfile.archive.source} · ${loadProfile.archive.cache}`;
    const hashes=[];for(const file of plugins){const data=await loadProfile.async('plug-in File/Blob read',()=>file.arrayBuffer(),file.size);mount(data,1);hashes.push(await loadProfile.async('plug-in SHA-256',async()=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',data)),b=>b.toString(16).padStart(2,'0')).join('')));}
    packageBridge=new RedlinePackages.PackageScene(runtime,scene,loadProfile);scene=loadProfile.sync('package scene preparation',()=>packageBridge.build());
    if(hashes.length){const bytes=new TextEncoder().encode(scene.source_sha256+'\n'+hashes.join('\n'));scene.source_sha256=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),b=>b.toString(16).padStart(2,'0')).join('');}
    const envRefs=new Int32Array(scene.environments.map(e=>packageBridge.ref(e.source)));if(!withBytes(envRefs.buffer,p=>runtime._rl_environment_catalog(p,envRefs.length)))throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
    const carRefs=new Int32Array(scene.cars.map(c=>packageBridge.ref(c.source))),mapRefs=new Int32Array(scene.tracks.map(t=>packageBridge.ref(t.source)));
    if(!withBytes(carRefs.buffer,c=>withBytes(mapRefs.buffer,m=>runtime._rl_package_catalog(c,carRefs.length,m,mapRefs.length))))throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
    if(scene.warnings.length)$('pluginStatus').textContent+=' · '+scene.warnings.join('; ');
  }
  scene.environments ||= [{name:'Daylight',source:'daylight.env'}];
  loadProfile.phase('asset namespace ready');$('menuStatus').textContent=`Arrow keys and Enter · Esc to return. ${scene.cars.length} car models / ${scene.tracks.length} tracks / ${scene.environments.length} weather choices / Quick Race, Time Trial, Challenges, About / Simulation, Arcade, Turbo Arcade, Strict / up to 11 AI opponents. Challenge demonstrations and Time Trial ghosts enabled; multiplayer unavailable.`;
  if(scene.tracks.length!==runtime._rl_track_count()||scene.tracks.some((t,i)=>t.source!==(packageBridge?packageBridge.nameAt(runtime._rl_track_source(i)):runtime.UTF8ToString(runtime._rl_track_source(i)))))throw new Error('Track manifest/runtime mismatch; rebuild the browser bundle');
  if(!packageMode){profileStorageKey+='.generated';menuPrefsKey+='.generated';$('pluginStatus').textContent='Generated diagnostic bundle · original shadow model bytes unavailable; use package mode for stencil shadows.';}
  if(plugins.length){profileStorageKey=RedlineProfile.KEY+'.packages.'+scene.source_sha256;menuPrefsKey+='.'+scene.source_sha256;}
  progressKey=profileStorageKey+'.progress18';bindingsKey=menuPrefsKey+'.bindings20';refreshBindings();
  try{const raw=localStorage.getItem(bindingsKey);if(raw){const data=JSON.parse(raw);if(data.version!==1||!Array.isArray(data.bindings)||data.bindings.length!==26||data.bindings.some(b=>!Number.isInteger(b.key)||b.key<0||b.key>2147483647||!Number.isInteger(b.pad)||b.pad< -1||b.pad>63||typeof b.name!=='string'||new TextEncoder().encode(b.name).length>31))throw new Error('Unsupported bindings');for(const [i,b] of data.bindings.entries()){const bytes=new TextEncoder().encode(b.name+'\0');if(!withBytes(bytes.buffer,p=>runtime._rl_binding_set(i,b.key,p,b.pad)))throw new Error('Invalid binding');}refreshBindings();}}catch{bindingsWritable=false;}

  localProfile=new RedlineProfile.Profile(scene,()=>({getItem:key=>localStorage.getItem(key===RedlineProfile.KEY?profileStorageKey:key),setItem:(key,value)=>localStorage.setItem(key===RedlineProfile.KEY?profileStorageKey:key,value),removeItem:key=>localStorage.removeItem(key===RedlineProfile.KEY?profileStorageKey:key)}));const startup={...localProfile.settings};
  for(const [key,items] of [['track',scene.tracks],['car',scene.cars]])if(params.has(key)){
    const index=Number(params.get(key));if(Number.isInteger(index)&&items[index])startup[key]=items[index].source;
  }
  if(params.has('opponent')){const index=Number(params.get('opponent'));if(index===-1)startup.opponent=null;else if(Number.isInteger(index)&&scene.cars[index])startup.opponent=scene.cars[index].source;}
  if(['0','1'].includes(params.get('reverse')))startup.reverse=params.get('reverse')==='1';
  if(['0','1'].includes(params.get('demo')))startup.demo=params.get('demo')==='1';
  if(['1','3'].includes(params.get('laps')))startup.laps=Number(params.get('laps'));
  const envChoice=params.get('environment');if(envChoice!==null){const i=Number(envChoice);if(Number.isInteger(i)&&scene.environments[i])startup.environment=scene.environments[i].source;}
  environment=Math.max(0,scene.environments.findIndex(e=>e.source===startup.environment));if(!runtime._rl_environment_select(environment))throw new Error('Environment initialization failed');
  scene.environments.forEach((e,i)=>$('environment').add(new Option(e.name,String(i))));$('environment').value=String(environment);
  track=scene.tracks.findIndex(t=>t.source===startup.track);car=scene.cars.findIndex(c=>c.source===startup.car);
  scene.track=scene.tracks[track];
  scene.tracks.forEach((t,i)=>$('track').add(new Option(t.name,String(i))));$('track').value=String(track);
  if(!packageMode){total=1;const runtimeData=await fetchFile('assets/runtime.rlbin');
  if(!loadProfile.sync('bootstrap mount/definition validation',()=>withBytes(runtimeData,ptr=>runtime._rl_mount_runtime(ptr,runtimeData.byteLength))))throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));}
  const roadSpans=loadProfile.sync('original road/map preparation',()=>runtime._rl_select_track(track));
  if(roadSpans<0)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));
  trackProbe(roadSpans);
  $('definitions').textContent=runtime._rl_definition_count();$('indexed').textContent=runtime._rl_asset_count().toLocaleString();
  // Index the whole catalog, but prepare graphics only when selected. The normal
  // original main menu does not need any race-track GPU resources.
  const textureIds=new Map(),meshIds=new Map(),geometryIds=new WeakMap(),installedTracks=new Set();
  async function uploadObjects(objects,extraTextures=[]){
    const keys=[...new Set(objects.map(o=>o.mesh))].filter(key=>!meshIds.has(key));
    const neededTextures=new Set(extraTextures.filter(id=>!textureIds.has(id)));
    for(const key of keys)for(const group of scene.meshes[key].groups)for(const id of [group.texture,group.light])if(id>=0&&!textureIds.has(id))neededTextures.add(id);
    const ids=[...neededTextures];total=loaded+ids.filter(id=>!scene.textures[id].cached&&!scene.textures[id].raw&&!scene.textures[id].raw3d&&!scene.textures[id].png&&!scene.textures[id].jpeg).length+keys.filter(key=>!scene.meshes[key].data).length;
    const controller=new AbortController();
    try{
      const textures=await parallel(ids,id=>{const t=scene.textures[id];if(t.cached||t.raw||t.raw3d||t.png||t.jpeg)return Promise.resolve(null);return fetchFile('assets/'+t.file,controller.signal);});
      const meshes=await parallel(keys,key=>scene.meshes[key].data?Promise.resolve(scene.meshes[key].data):fetchFile('assets/'+scene.meshes[key].file,controller.signal));
      $('status').textContent='Preparing original textures / uploading mip levels';
      for(const [i,id] of ids.entries()){
        const t=scene.textures[id],data=textures[i];
        if(t.cached){const gpu=loadProfile.sync('original mip texture upload'+(loadProfile.gpuSync?' + GPU wait':''),()=>{if(loadProfile.gpuSync)runtime._rl_gpu_finish();const gpu=runtime._rl_texture_asset(t.ref,params.get('forceRGBA')==='1'?1:0);if(loadProfile.gpuSync)runtime._rl_gpu_finish();return gpu;});if(gpu<0)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));textureIds.set(id,gpu);runtime._rl_asset_release(t.ref);continue;}
        let pixels=data;if(t.png)pixels=await loadProfile.async('package PNG decoding',()=>RedlinePNG.decode(t.encoded).then(image=>image.pixels.buffer).catch(error=>{throw new Error('PNG '+t.name+': '+error.message);}),t.encoded.byteLength);if(t.jpeg)pixels=await loadProfile.async('package JPEG decoding',()=>RedlineJPEG.decode(t.encoded).then(image=>image.pixels.buffer).catch(error=>{throw new Error('JPEG '+t.name+': '+error.message);}),t.encoded.byteLength);if(t.raw3d)pixels=packageBridge.get(t.name).slice(0,t.width*t.height*4).buffer;if(t.raw){const rgb=packageBridge.get(t.name);pixels=new Uint8Array(t.width*t.height*4);for(let i=0;i<rgb.length/3;i++){pixels.set(rgb.subarray(i*3,i*3+3),i*4);pixels[i*4+3]=255;}pixels=pixels.buffer;}
        if(t.id!==id||pixels.byteLength!==t.width*t.height*4)throw new Error('Invalid texture payload: '+t.name);
        const gpu=loadProfile.sync('RGBA upload/mipmap generation'+(loadProfile.gpuSync?' + GPU wait':''),()=>{if(loadProfile.gpuSync)runtime._rl_gpu_finish();const gpu=withBytes(pixels,ptr=>runtime._rl_texture(t.width,t.height,ptr));if(loadProfile.gpuSync)runtime._rl_gpu_finish();return gpu;},pixels.byteLength);if(gpu<0)throw new Error('Texture upload failed: '+t.name);textureIds.set(id,gpu);if(t.png||t.jpeg)delete t.encoded;
      }
      $('status').textContent='Preparing original meshes / uploading geometry';
      for(const [i,key] of keys.entries()){
        if(meshes[i].byteLength%40)throw new Error('Invalid mesh payload: '+key);
        // Stock null/flare models legitimately contain no drawable triangles.
        if(!meshes[i].byteLength){if(scene.meshes[key].groups.length)throw new Error('Missing mesh vertices: '+key);meshIds.set(key,-1);continue;}
        if(geometryIds.has(meshes[i])){meshIds.set(key,geometryIds.get(meshes[i]));continue;}
        const gpu=loadProfile.sync('mesh preparation/upload'+(loadProfile.gpuSync?' + GPU wait':''),()=>{if(loadProfile.gpuSync)runtime._rl_gpu_finish();const gpu=withBytes(meshes[i],ptr=>runtime._rl_mesh(ptr,meshes[i].byteLength/40));if(loadProfile.gpuSync)runtime._rl_gpu_finish();return gpu;},meshes[i].byteLength);if(gpu<0)throw new Error('Mesh upload failed: '+key);meshIds.set(key,gpu);geometryIds.set(meshes[i],gpu);
      }
    }catch(error){controller.abort();throw error;}
  }
  function instances(objects,id,map=-1,carParts=false){
    const started=performance.now();for(const [objectIndex,obj] of objects.entries()){
      const transform=new Float32Array([...obj.pos,...obj.rotation,...obj.scale]);
      withBytes(transform.buffer,ptr=>{
        for(const group of scene.meshes[obj.mesh].groups){
          const tex=group.texture<0?-1:textureIds.get(group.texture),light=group.light<0?-1:textureIds.get(group.light);
          if(!runtime._rl_draw(meshIds.get(obj.mesh),group.start,group.count,tex,light,group.flags,id,ptr))throw new Error('Invalid scene draw');
          if(group.lightSource)runtime._rl_last_draw_light_ref(packageBridge.ref(group.lightSource),group.lightFlags||0);
          runtime._rl_last_draw_track(map);runtime._rl_last_draw_map(obj.mapObject??-1);
          runtime._rl_last_draw_race_only(obj.raceOnly?1:0);runtime._rl_last_draw_part(obj.part??((id<scene.cars.length||carParts)&&objectIndex>=objects.length-4?objectIndex-(objects.length-4):-1));runtime._rl_last_draw_env_flags(obj.envFlags||0);
        }
      });
    }loadProfile.add('scene instance registration',performance.now()-started);
  }
  const installedPaints=new Set();
  ensurePaint=async(index,color)=>{if(installedPaints.has(index+':'+color))return;const objects=packageBridge?packageBridge.prepareCar(index,color):scene.cars[index]?.variants[color];if(!objects)throw new Error('Unsupported car paint');await uploadObjects(objects);instances(objects,color===0?index:1000+index*256+color,-1,true);installedPaints.add(index+':'+color);if(scene.warnings.length)$('pluginStatus').textContent=plugins.map(f=>f.name).join(' → ')+' · '+scene.warnings.join('; ');};
  ensureTrack=async index=>{if(installedTracks.has(index))return;const objects=packageBridge?packageBridge.prepareTrack(index):scene.tracks[index].objects;await uploadObjects(objects);try{instances(objects,100,index);installedTracks.add(index);}catch(error){runtime._rl_remove_track_draws(index);throw error;}};
  ensureEnvironment=async(index,env)=>{if(!packageBridge)return;const state=packageBridge.prepareEnvironment(index,env);await uploadObjects([],[...state.sky,...Object.values(state.effects),...state.lightmaps.map(l=>l.texture)]);for(const [name,id] of Object.entries(state.effects)){const bytes=new TextEncoder().encode(name+'\0');withBytes(bytes.buffer,p=>runtime._rl_bind_particle(p,textureIds.get(id)));}for(const l of state.lightmaps)runtime._rl_bind_environment_light(l.base,state.flags,l.ref,textureIds.get(l.texture));for(const id of state.sky)runtime._rl_bind_sky_ref(scene.textures[id].ref,textureIds.get(id));scene.activeEnvironment=state;};
  await uploadObjects([],[...Object.values(scene.effects),...Object.values(scene.ui)]);
  for(const [name,id] of Object.entries(scene.effects)){const bytes=new TextEncoder().encode(name+'\0');withBytes(bytes.buffer,ptr=>runtime._rl_bind_particle(ptr,textureIds.get(id)));}
  for(const [name,id] of Object.entries(scene.ui)){const t=scene.textures[id],bytes=new TextEncoder().encode(name+'\0');withBytes(bytes.buffer,ptr=>runtime._rl_bind_ui(ptr,textureIds.get(id),t.width,t.height));}
  await ensurePaint(car,0);if(params.get('race')==='1'||params.get('diagnostics')==='1'){await ensureTrack(track);await ensureEnvironment(track,environment);}
  for(const [i,c] of scene.cars.entries()) {$('car').add(new Option(c.name,String(i)));$('opponent').add(new Option('AI · '+c.name,String(i)));}
  $('car').value=String(car);$('laps').value=String(startup.laps);$('direction').value=startup.reverse?'1':'0';$('driver').value=startup.demo?'1':'0';
  $('gameMode').value=String(startup.mode||0);if(['0','1','2','3'].includes(params.get('mode')))$('gameMode').value=params.get('mode');
  $('opponent').value=String(scene.cars.findIndex(c=>c.source===startup.opponent));
  for(let i=1;i<=11;i++)$('opponentCount').add(new Option(String(i),String(i)));
  const count=Number(params.get('opponents'));$('opponentCount').value=String(Number.isInteger(count)&&count>=1&&count<=11?count:startup.opponents?.length||1);if(params.has('opponents')&&count>=1&&count<=11&&$('opponent').value==='-1')$('opponent').value=String(car);
  for(const id of ['studio','city','drive','car','track','reset','rotate'])$(id).disabled=false;
  $('checked').textContent=Object.values(scene.validation).reduce((a,b)=>a+b,0).toLocaleString();
  $('size').textContent=(bytes/1048576).toFixed(1)+' MiB';
  $('status').textContent='Ready · Original assets / WASM renderer';$('progress').hidden=true;
  for(const [id,method] of presentationControls)runtime[method]($(id).checked?1:0);
  if(sound){sound.stop();sound.scene=scene;sound.buffers.clear();sound.failed.clear();sound.cars=[];}else sound=new RedlineAudio(scene,runtime);sound.setVolume(Number($('soundVolume').value)/100);
  selectView('studio');window.redlinePreview={runtime,scene};window.redlineAudio=sound;
  if(params.get('race')==='1')await startDrive();else if(params.get('diagnostics')!=='1')openOriginalMenu();
  if(view==='menu')await loadProfile.async('first published menu frame',()=>new Promise((resolve,reject)=>{const start=performance.now(),timer=setInterval(()=>{if(runtime._rl_ui_message_count()>0){clearInterval(timer);resolve();}else if(runtime._rl_menu_status()<0||performance.now()-start>30000){clearInterval(timer);reject(new Error(runtime.UTF8ToString(runtime._rl_menu_error())||'Menu frame timed out'));}},20);}));
  if(!loadProfile.wall)loadProfile.finish();activePlugins=plugins;sessionReady=true;window.redlinePreview.generation=++sessionGeneration;
  if(!monitorsStarted){monitorsStarted=true;startMonitors();}
}
function startMonitors(){
  setInterval(()=>menuTick().catch(fail),20);
  setInterval(()=>loadProfile.render(),1000);
  setInterval(()=>{
    if(view==='menu'){sound?.updateMenu();return;}if(view!=='drive'){sound?.update(false);return;}const state=driveState();if(!state)return;window.redlineDrive=state;
    $('speed').textContent=Math.round(state[3])+' km/h';$('rpm').textContent=Math.round(state[4]).toLocaleString()+' rpm';
    $('gear').textContent=state[5]===0?'N':state[5]===-1?'R':String(Math.round(state[5]));
    $('wheelContacts').textContent=Math.round(state[7])+' / '+scene.cars[car].numWheels;$('countdown').textContent=state[11]?'Paused':state[12]>0?state[12].toFixed(1)+' s':'Go';
    const racePtr=runtime._rl_race_state()/4;
    const race=Array.from(runtime.HEAPF32.subarray(racePtr,racePtr+21));window.redlineRace=race;
    sound?.update(!state[11]&&(!race[4]||race[12]>1||runtime._rl_session_kind()===3)&&!document.hidden);soundLabels();
    if(!menuSession||[-1,1,3].includes(Number($('laps').value)))captureLaps(race);captureGhost();
    const clock=seconds=>{const hundredths=Math.round(Math.max(0,seconds)*100);return Math.floor(hundredths/6000)+':'+String(Math.floor(hundredths/100)%60).padStart(2,'0')+'.'+String(hundredths%100).padStart(2,'0');};
    $('racePosition').textContent=race[13]+' / '+race[12];
    $('opponentState').textContent=race[12]<2?'None':race[12]>2?(race[12]-1)+' AI drivers · '+Array.from({length:race[12]-1},(_,i)=>runtime.HEAPF32[runtime._rl_player_state(i+1)/4+7]).filter(Boolean).length+' finished':race[17]?'Finished':Math.round(race[16])+' km/h · lap '+race[18];
    $('lap').textContent=race[1]===-1?race[0]+' · Time Trial':race[0]+' / '+race[1];$('raceTime').textContent=clock(race[6]);
    $('lapTime').textContent=clock(race[7]);$('bestLap').textContent=race[9]?clock(race[9]):'—';
    $('checkpoint').textContent=(race[3]+1)+' / '+race[11];$('solidCount').textContent=String(race[10]);
    if(race[4])$('countdown').textContent='Finished';
    $('raceResult').hidden=!race[4]&&!race[5]&&race[14]!==1;
    $('raceResult').textContent=race[4]?(race[5]?'Finished · disqualified':'Finished '+(race[12]>1?'· '+race[13]+'/'+race[12]+' ':'')+'· '+clock(race[6]))+' · R to race again': race[5]?'Protected object hit · disqualified':'Opponent finished · keep racing';
    const fault=runtime.UTF8ToString(runtime._rl_drive_fault());if(fault&&!driveFaultReported){driveFaultReported=true;fail(new Error(fault));}
  },100);
  let last=runtime._rl_frames(),stamp=performance.now();
  setInterval(()=>{const now=performance.now(),frame=runtime._rl_frames();$('fps').textContent=Math.round(1000*(frame-last)/(now-stamp))+' fps';last=frame;stamp=now;},1000);
}
loadSession().catch(fail).finally(()=>{sessionLoading=false;});

function showMenuView(){if(menuSession)trackControls(true);view='menu';auto=false;sound?.stop();canvas.parentElement.classList.add('originalRace');$('driving').hidden=true;$('contact').hidden=true;canvas.focus();}
function openOriginalMenu(){if(menuSession&&runtime._rl_menu_status()===2){selectView('studio');runtime._rl_menu_race_end();showMenuView();return;}if(view==='drive')selectView('studio');if(runtime._rl_menu_open()){
  menuSession=true;try{const raw=localStorage.getItem(progressKey);if(raw){const p=JSON.parse(raw);if(p.version!==1||p.source!==scene.source_sha256||!Array.isArray(p.data)||p.data.length!==33||p.data.some(x=>!Number.isInteger(x)||x<-2147483648||x>2147483647)||!withBytes(new Int32Array(p.data).buffer,ptr=>runtime._rl_menu_restore_progress(ptr,33)))throw new Error('Unsupported/corrupt progress');}}catch{progressWritable=false;}
  document.body.classList.add('originalShell');trackControls(true);showMenuView();try{
    const raw=localStorage.getItem(menuPrefsKey);
    if(raw){if(raw.length>4096)throw new Error('Oversized menu options');const p=JSON.parse(raw);if(p?.version!==1||!Array.isArray(p.values)||(p.values.length!==5&&p.values.length!==6&&p.values.length!==8&&p.values.length!==9&&p.values.length!==10&&p.values.length!==11)||p.values.some(v=>typeof v!=='number'||!Number.isFinite(v)))throw new Error('Unsupported menu options');if(p.source===scene.source_sha256)p.values.forEach((v,i)=>runtime._rl_menu_set_pref(i,v));}
  }catch{menuPrefsWritable=false;}

}}
let lastMenuPrefs='';
async function menuTick(flush=false){
 if(!runtime||!menuSession||(packageChanging&&!flush))return;
 const progressPtr=runtime._rl_menu_progress()/4,progress=JSON.stringify({version:1,source:scene.source_sha256,data:Array.from(runtime.HEAP32.subarray(progressPtr,progressPtr+33))});if(progress!==lastProgress){lastProgress=progress;if(progressWritable)try{localStorage.setItem(progressKey,progress);}catch{progressWritable=false;}}
 const status=runtime._rl_menu_status();if(status<0){menuSession=false;document.body.classList.add('showBrowserTools');if(!$('error').textContent)fail(new Error(runtime.UTF8ToString(runtime._rl_menu_error())));return;}if(status===0&&view==='menu')$('menuStatus').textContent='Redline exited. Reload this page to start again.';
 if(document.body.classList.contains('showBrowserTools')){
  const p=runtime._rl_menu_input_trace()/4,t=Array.from(runtime.HEAP32.subarray(p,p+7));
  $('inputDebug').textContent=`Menu: ${runtime.UTF8ToString(runtime._rl_menu_title())} (status ${status})\nKeys queued/read: ${t[0]}/${t[1]}; pending: ${t[6]}; last queued/read: ${t[4]}/${t[5]}\nFlushes: ${t[2]}; focus changes: ${t[3]}; focused: ${document.hasFocus()}\n${inputEvents.join('\n')}`;
 }
 const values=Array.from({length:11},(_,i)=>runtime._rl_menu_pref(i));if(sound&&Math.abs(sound.volume-values[3])>1e-6)sound.setVolume(values[3]);$('soundVolume').value=String(Math.round(values[3]*100));
 const encoded=JSON.stringify({version:1,source:scene.source_sha256,values});if(encoded!==lastMenuPrefs){lastMenuPrefs=encoded;if(menuPrefsWritable)try{localStorage.setItem(menuPrefsKey,encoded);}catch{menuPrefsWritable=false;}}
 if(flush||menuRequestBusy)return;const ptr=runtime._rl_menu_request()/4,q=Array.from(runtime.HEAP32.subarray(ptr,ptr+11));if(!q[0]||q[1]===menuLastRequest)return;
 // Acknowledgement is consumed only when the suspended C++ loop resumes.
 // Never execute the same asset/race handoff twice in that interval.
 menuLastRequest=q[1];menuRequestBusy=true;
 try{
  if(q[0]===4)await new Promise(resolve=>{bindingCapture={action:q[2],resolve};});
  else if(q[0]===2)await ensurePaint(q[2],q[3]);
  else if(q[0]===1||q[0]===3){
   runtime._rl_background_stop();menuReplay=q[0]===3;$('gameMode').value=String(q[10]);
   if(!menuReplay){const p=runtime._rl_menu_grid()/4;menuGrid=Array.from({length:runtime.HEAP32[p]},(_,i)=>[runtime.HEAP32[p+1+i*2],runtime.HEAP32[p+2+i*2]]);}else menuGrid=null;
   await ensureTrack(q[6]);await ensureEnvironment(q[6],q[9]);if(!runtime._rl_environment_select(q[9]))throw new Error('Menu weather unavailable');await ensurePaint(q[2],q[3]);if(q[4]>=0)await ensurePaint(q[4],q[5]);
   const spans=runtime._rl_select_track(q[6]);if(spans<0)throw new Error(runtime.UTF8ToString(runtime._rl_runtime_error()));track=q[6];scene.track=scene.tracks[track];$('track').value=String(track);trackProbe(spans);
   environment=q[9];$('environment').value=String(environment);car=q[2];menuPaint=[q[3],q[5]];$('opponentCount').value=String(Math.max(1,(menuGrid?.length||1)-1));$('car').value=String(car);$('opponent').value=String(q[4]);$('direction').value=String(q[8]);$('driver').value='0';
   if(![...$('laps').options].some(o=>Number(o.value)===q[7]))$('laps').add(new Option(String(q[7])+' laps',String(q[7])));$('laps').value=String(q[7]);if(!await startDrive())throw new Error('Original menu race start failed');trackControls(true);
  }
  runtime._rl_menu_ack(q[1],1);
 }catch(error){runtime._rl_menu_ack(q[1],0);fail(error);}finally{menuRequestBusy=false;}
}
