// A zero GL error is NOT sufficient: incomplete mip chains sample black.
const assert=require('node:assert/strict');const{chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const page=await browser.newPage({viewport:{width:1280,height:900}});await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?diagnostics=1');await page.waitForFunction(()=>window.redlinePreview,null,{timeout:60000});
 const result=await page.evaluate(async()=>{
  const r=redlinePreview.runtime,gl=document.querySelector('#canvas').getContext('webgl2');
  function bytes(data,fn){const p=r._malloc(data.byteLength);try{r.HEAPU8.set(new Uint8Array(data.buffer,data.byteOffset,data.byteLength),p);return fn(p);}finally{r._free(p);}}
  const names=Array.from({length:r._rl_asset_count()},(_,i)=>r.UTF8ToString(r._rl_asset_name(i)));
  async function sample(texture,scene,span){const vertices=new Float32Array([-1,-1,1,-1,1,1,-1,-1,1,1,-1,1].flatMap((_,i,a)=>i%2?[]:[a[i],a[i+1],0,0,0,1,.5+a[i]*span/2,.5+a[i+1]*span/2,0,0]));
   const mesh=bytes(vertices,p=>r._rl_mesh(p,6));bytes(new Float32Array([0,0,0,0,0,0,1,1,1]),p=>r._rl_draw(mesh,0,6,texture,-1,1|2048,scene,p));r._rl_camera(scene,0,0,4,0,0,0);await new Promise(requestAnimationFrame);return await new Promise(resolve=>requestAnimationFrame(()=>{const p=new Uint8Array(4);gl.readPixels(gl.drawingBufferWidth/2|0,gl.drawingBufferHeight/2|0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,p);resolve([...p]);}));}
  const out=[];let scene=70;
  for(const name of ['4lane.pct.txr','500gthotrod.pct.txr']){const ref=names.indexOf(name);if(ref<0)throw new Error('Missing fixture '+name);const auto=r._rl_texture_asset(ref,0),rgba=r._rl_texture_asset(ref,1);if(auto<0||rgba<0)throw new Error(r.UTF8ToString(r._rl_runtime_error()));
   const p=r._rl_asset_data(ref),n=r._rl_asset_size(ref),v=new DataView(r.HEAPU8.buffer,p,n),count=v.getUint32(0),last=v.getUint32(4+4*(count-1));const rawTail=[...r.HEAPU8.subarray(p+last+36,p+last+40)];
   out.push({name,rawTail,nearAuto:await sample(auto,scene++,0),nearRGBA:await sample(rgba,scene++,0),farAuto:await sample(auto,scene++,65536),farRGBA:await sample(rgba,scene++,65536)});
  }return {textures:out,error:r._rl_gl_error()};
 });
 for(const t of result.textures){assert.ok(t.nearRGBA.slice(0,3).some(c=>c>20),JSON.stringify(t));assert.deepEqual(t.nearAuto,t.nearRGBA,JSON.stringify(t));assert.deepEqual(t.farAuto,t.farRGBA,JSON.stringify(t));assert.ok(t.farAuto.slice(0,3).every((c,i)=>Math.abs(c-t.rawTail[i])<=2),JSON.stringify(t));}
 assert.equal(result.error,0);console.log('PASS: actual original mixed DXT/raw .txr mip chains render non-black base pixels and the exact stored raw tail; automatic uploads match forced RGBA.');
}finally{await browser.close()}})().catch(e=>{console.error(e);process.exit(1)});
