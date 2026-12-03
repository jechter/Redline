const assert=require('node:assert/strict');const {chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
const page=await browser.newPage({viewport:{width:1280,height:900}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?diagnostics=1');await page.waitForFunction(()=>window.redlinePreview,null,{timeout:60000});
assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_ui_triangles()),0);assert.equal(await page.evaluate(()=>redlineAudio.context),undefined);
await page.click('#soundToggle');await page.waitForFunction(()=>redlineAudio.context?.state==='running'&&redlineAudio.enabled);
await page.click('#drive');await page.waitForFunction(()=>redlineAudio.loops.size>=3);await page.waitForTimeout(1000);
assert.ok(await page.evaluate(()=>redlinePreview.runtime._rl_ui_triangles()>0));
assert.ok(await page.evaluate(()=>[...redlineAudio.loops.values()].some(n=>n.source)));
const decoded=await page.evaluate(async()=>{const name=redlinePreview.scene.cars[0].audio.engineSample,b=await redlineAudio.buffers.get(name),m=redlinePreview.scene.audio[name],data=b.getChannelData(0);return {duration:b.duration,expected:m.frames/m.rate,peak:data.reduce((p,x)=>Math.max(p,Math.abs(x)),0)};});
assert.ok(Math.abs(decoded.duration-decoded.expected)<.001);assert.ok(decoded.peak>.1);
await page.evaluate(()=>redlineAudio.shot('crash.wav.ima',1,0));await page.waitForFunction(()=>redlineAudio.shots.size>0);
// First release the countdown, then exercise exhaust and tire effects.
await page.keyboard.down('ArrowUp');await page.waitForFunction(()=>redlinePreview.runtime._rl_particle_count()>0,null,{timeout:15000});await page.keyboard.up('ArrowUp');
assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
await page.locator('#particlesEnabled').uncheck();assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_particle_count()),0);await page.locator('#particlesEnabled').check();
await page.click('#pauseDrive');await page.waitForTimeout(150);assert.equal(await page.evaluate(()=>redlineAudio.loops.size+redlineAudio.shots.size),0);
await page.click('#pauseDrive');await page.waitForFunction(()=>redlineAudio.loops.size>=3);
await page.click('#soundToggle');assert.equal(await page.evaluate(()=>redlineAudio.enabled),false);assert.equal(await page.evaluate(()=>redlineAudio.loops.size),0);
await page.click('#soundToggle');await page.waitForFunction(()=>[...redlineAudio.loops.values()].some(n=>n.source));
await page.click('#studio');assert.equal(await page.evaluate(()=>redlineAudio.loops.size),0);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_ui_triangles()),0);
assert.deepEqual(errors,[]);console.log('PASS: gesture audio unlock, original decoded loops, HUD visibility, particles/GL, effects toggle, pause/resume/mute/view cleanup.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1);});
