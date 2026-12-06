'use strict';
const assert=require('node:assert/strict'),{chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const page=await browser.newPage({viewport:{width:1280,height:950}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?race=1&car=1&opponent=-1');await page.waitForFunction(()=>window.redlineDrive,null,{timeout:120000});
 await page.evaluate(()=>{const r=redlinePreview.runtime;r._rl_drive_pause(1);r._rl_original_camera(0);r._rl_camera(101,.7,.55,9,0,0,0);});
 const frame=async()=>{const n=await page.evaluate(()=>redlinePreview.runtime._rl_frames());await page.waitForFunction(n=>redlinePreview.runtime._rl_frames()>n+1,n);};await frame();await page.waitForTimeout(1200);
 const sample=()=>page.evaluate(()=>{const r=redlinePreview.runtime;return {pose:Array.from(r.HEAPF32.subarray(r._rl_drive_state()/4,r._rl_drive_state()/4+11)),rng:r._rl_menu_rng_fingerprint(),stats:Array.from(r.HEAPU32.subarray(r._rl_shadow_stats()/4,r._rl_shadow_stats()/4+5)),error:r.UTF8ToString(r._rl_drive_fault())};});
 const before=await sample();assert.equal(before.error,'');assert.equal(before.stats[0],1);assert.ok(before.stats[1]>0&&before.stats[2]>=4&&before.stats[3]>100&&before.stats[4]>=4);
 const on=await page.locator('#canvas').screenshot({path:'build/proof/shadow29-stencil.png'});await page.evaluate(()=>redlinePreview.runtime._rl_shadows_enable(0));await frame();const off=await page.locator('#canvas').screenshot({path:'build/proof/shadow29-disabled.png'});assert.notDeepEqual(on,off);
 const pixels=await page.evaluate(async images=>{const rgba=await Promise.all(images.map(async data=>{const image=await createImageBitmap(new Blob([Uint8Array.from(atob(data),c=>c.charCodeAt(0))],{type:'image/png'}));const canvas=new OffscreenCanvas(image.width,image.height),ctx=canvas.getContext('2d');ctx.drawImage(image,0,0);const bytes=ctx.getImageData(0,0,image.width,image.height).data;image.close();return bytes;}));let darker=0,brighter=0;for(let i=0;i<rgba[0].length;i+=4){if([0,1,2].some(j=>rgba[0][i+j]<rgba[1][i+j]-2))darker++;if([0,1,2].some(j=>rgba[0][i+j]>rgba[1][i+j]+2))brighter++;}return {darker,brighter};},[on.toString('base64'),off.toString('base64')]);assert.ok(pixels.darker>1000);assert.equal(pixels.brighter,0,'Authored black daylight shadows must darken, never brighten or overlay unrelated textures');

 const after=await sample();assert.deepEqual(after.pose,before.pose);assert.equal(after.rng,before.rng);assert.equal(after.stats[0],0);
 await page.evaluate(()=>redlinePreview.runtime._rl_shadows_enable(1));await frame();assert.deepEqual((await sample()).stats,before.stats);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
 console.log('PASS: actual stencil-shadow pixels, authored car/scenery/wheel volumes, near/far layers, stable paused physics/RNG, toggle restoration/GL.');
}finally{await browser.close()}})().catch(e=>{console.error(e);process.exit(1)});
