// Real WebGL pixels, not screenshots whose appearance can silently regress.
const assert=require('node:assert/strict');const {chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const page=await browser.newPage({viewport:{width:1280,height:900}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?diagnostics=1');await page.waitForFunction(()=>window.redlinePreview,null,{timeout:60000});
 const results=await page.evaluate(async()=>{
  const r=redlinePreview.runtime,gl=document.querySelector('#canvas').getContext('webgl2'),alpha=2|1|2048|32,solid=1|2048;
  function bytes(data,fn){const p=r._malloc(data.byteLength);try{r.HEAPU8.set(new Uint8Array(data.buffer,data.byteOffset,data.byteLength),p);return fn(p);}finally{r._free(p);}}
  const texture=(rgba)=>bytes(new Uint8Array(rgba),p=>r._rl_texture(rgba.length/4,1,p));
  // Constant UV per quad samples the center of either atlas texel, avoiding filtering ambiguity.
  function quad(z,u=.25){return [-1,-1,1,-1,1,1,-1,-1,1,1,-1,1].flatMap((_,i,a)=>i%2?[]:[a[i],a[i+1],z,0,0,1,u,.5,0,0]);}
  const mesh=vertices=>bytes(new Float32Array(vertices),p=>r._rl_mesh(p,vertices.length/10));
  function draw(scene,vertices,tex,flags,z=0){const m=mesh(vertices);return bytes(new Float32Array([0,0,z,0,0,0,1,1,1]),p=>r._rl_draw(m,0,vertices.length/10,tex,-1,flags,scene,p));}
  async function pixel(scene,angle=0){r._rl_camera(scene,angle,0,4,0,0,0);await new Promise(requestAnimationFrame);return await new Promise(resolve=>requestAnimationFrame(()=>{const data=new Uint8Array(4);gl.readPixels(gl.drawingBufferWidth/2|0,gl.drawingBufferHeight/2|0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,data);resolve([...data]);}));}
  const rb=texture([255,0,0,255,0,0,255,255]),hole=texture([255,0,0,0,0,0,255,255]),glass=texture([255,0,0,128,0,0,255,128]),green=texture([0,255,0,255]),mask=texture([255,0,0,64,0,0,255,255]);
  const out={};
  // Near side drawn BEFORE far side in one double-sided, disable-shadow alpha group (wheel flags).
  draw(90,[...quad(1),...quad(0,.75)],rb,alpha);out.core=await pixel(90);
  draw(91,[...quad(1),...quad(0,.75)],hole,alpha);out.hole=await pixel(91);
  draw(92,quad(-1),green,solid);draw(92,[...quad(1),...quad(0,.75)],glass,alpha);out.glass=await pixel(92);
  // Global ordering across distinct draws and object translations, not just within a mesh.
  draw(93,quad(-1),green,solid);draw(93,quad(0),glass,alpha,1);draw(93,quad(0,.75),glass,alpha);out.transformed=await pixel(93);
  draw(94,[...quad(1),...quad(0,.75)],mask,alpha|16);out.test=await pixel(94);
  draw(95,quad(1),hole,solid);out.forced=await pixel(95);
  // Moving past two double-sided glass layers must reverse their order.
  draw(96,[...quad(1),...quad(0,.75)],glass,alpha);out.front=await pixel(96);out.back=await pixel(96,Math.PI);
  const normal=(y)=>quad(0).map((v,i)=>i%10===4?y:i%10===5?0:v);
  draw(97,normal(1),rb,1);draw(98,normal(-1),rb,1);out.up=await pixel(97);out.down=await pixel(98);
  r._rl_lighting_enable(0);out.legacyUp=await pixel(97);out.legacyDown=await pixel(98);r._rl_lighting_enable(1);
  await pixel(96);
  out.stats=r._rl_render_stats?Array.from(r.HEAPU32.subarray(r._rl_render_stats()/4,r._rl_render_stats()/4+5)):[];out.error=r._rl_gl_error();return out;
 });
 const near=(got,expected)=>got.slice(0,3).every((x,i)=>Math.abs(x-expected[i])<=3);
 assert.ok(near(results.core,[255,0,0]),JSON.stringify(results));assert.ok(near(results.hole,[0,0,255]),JSON.stringify(results));
 assert.ok(near(results.glass,[128,63,64]),JSON.stringify(results));assert.ok(near(results.transformed,[128,63,64]),JSON.stringify(results));
 assert.ok(near(results.test,[0,0,255]),JSON.stringify(results));assert.ok(near(results.forced,[255,0,0]),JSON.stringify(results));
 assert.ok(results.front[0]>results.front[2]+50&&results.back[2]>results.back[0]+50,JSON.stringify(results));
 assert.ok(results.up[0]>results.down[0]*1.5,JSON.stringify(results));assert.ok(Math.abs(results.legacyUp[0]-results.legacyDown[0])<2);
 assert.ok(results.stats[1]>0&&results.stats[2]>0&&results.stats[3]>0);assert.equal(results.error,0);
 // Original stock car materials and both wheel sides, with ordinary camera orbit.
 for(const car of ['0','1','2']){
  await page.selectOption('#car',car);
  for(const angle of [-Math.PI/2,.7,Math.PI/2,2.5]){
   await page.evaluate(a=>redlinePreview.runtime._rl_camera(Number(document.querySelector('#car').value),a,.2,6,0,.65,0),angle);
   await page.waitForTimeout(35);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
  }
 }
 assert.deepEqual(errors,[]);
 console.log('PASS: GPU pixels for depth-writing alpha cores, transparent holes, global/within-mesh soft-alpha order, transformed instances, explicit alpha-test, forced-opaque faces and directional lighting.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1);});
