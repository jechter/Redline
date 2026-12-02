'use strict';
const $ = id => document.getElementById(id);
const canvas = $('canvas');
let runtime, scene, view = 'studio', car = 0, auto = false;
let yaw = .7, pitch = .25, distance = 7, target = [0,.65,0], bytes = 0, loaded = 0, total = 1;
function fail(error) {
  console.error(error); $('status').textContent = 'Preview could not start';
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
  runtime._rl_camera(view==='city'?100:car,yaw,pitch,distance,...target);
}
function reset() {
  if(view==='city') {yaw=.85;pitch=.6;distance=850;target=[-15,0,-115];}
  else {yaw=.7;pitch=.25;distance=7;target=[0,.65,0];}
  camera();
}
function selectView(next) {
  view=next; $('studio').setAttribute('aria-pressed',String(view==='studio'));
  $('city').setAttribute('aria-pressed',String(view==='city'));
  $('car').disabled=view==='city';
  $('contact').hidden=view!=='city';
  $('title').textContent=view==='city'?scene.track.name:scene.cars[car].name;
  $('sceneLabel').textContent=view==='city'?'Original track geometry':'Original vehicle geometry';
  $('mass').textContent=Math.round(runtime._rl_car_value(car,0)).toLocaleString()+' kg';
  $('power').textContent=Math.round(runtime._rl_car_value(car,1)/1000)+' kW';
  reset();
  if(view==='city')updateProbe(false);
}
$('studio').onclick=()=>selectView('studio');$('city').onclick=()=>selectView('city');
$('car').onchange=()=>{car=Number($('car').value);selectView('studio');};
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
  if(runtime&&auto&&!document.hidden) {yaw+=(Math.min(now-previous,50)/1000)*.25;camera();}
  previous=now;requestAnimationFrame(animate);
}
requestAnimationFrame(animate);
(async()=>{
  runtime = await createRedline({canvas,print:console.log,printErr:console.error,onAbort:reason=>fail(new Error(String(reason)))});
  resize();if(!runtime._rl_init())throw new Error('WebGL 2 or shader initialization failed');
  const response=await fetch('assets/scene.json');if(!response.ok)throw new Error('Scene manifest missing. Run the asset build step.');
  scene=await response.json();if(scene.version!==1)throw new Error('Unsupported asset bundle version');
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
    for(const obj of objects) {
      const transform=new Float32Array([...obj.pos,...obj.rotation,...obj.scale]);
      withBytes(transform.buffer,ptr=>{
        for(const group of scene.meshes[obj.mesh].groups) {
          const tex=group.texture<0?-1:textureIds[group.texture];
          const light=group.light<0?-1:textureIds[group.light];
          if(!runtime._rl_draw(meshIds[obj.mesh],group.start,group.count,tex,light,group.flags,id,ptr))throw new Error('Invalid scene draw');
        }
      });
    }
  }
  scene.cars.forEach((c,i)=>instances(c.objects,i));instances(scene.track.objects,100);
  for(const [i,c] of scene.cars.entries()) {const option=new Option(c.name,String(i));$('car').add(option);}
  for(const id of ['studio','city','car','reset','rotate'])$(id).disabled=false;
  $('checked').textContent=Object.values(scene.validation).reduce((a,b)=>a+b,0).toLocaleString();
  $('size').textContent=(bytes/1048576).toFixed(1)+' MiB';
  $('status').textContent='Ready · Original assets / WASM renderer';$('progress').hidden=true;
  selectView('studio');window.redlinePreview={runtime,scene};
  let last=runtime._rl_frames(),stamp=performance.now();
  setInterval(()=>{const now=performance.now(),frame=runtime._rl_frames();$('fps').textContent=Math.round(1000*(frame-last)/(now-stamp))+' fps';last=frame;stamp=now;},1000);
})().catch(fail);
