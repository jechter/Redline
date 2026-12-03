const assert=require('node:assert/strict');const{chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const page=await browser.newPage({viewport:{width:1280,height:950}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?diagnostics=1');await page.waitForFunction(()=>window.redlinePreview,null,{timeout:60000});
 assert.equal(await page.locator('#hudCanvas').count(),0);assert.equal(await page.locator('#raceHud').count(),0);
 const assets=await page.evaluate(()=>{const s=redlinePreview.scene;return{font:s.textures[s.ui['font.tif']],diamond:s.textures[s.ui['whitediamond.pct']]}});
 assert.equal(assets.font.width,1024);assert.match(assets.diamond.name,/whitediamond/);assert.equal(assets.diamond.width,16);
 for(const [car,tacho]of [['0','tacho7k'],['1','tacho7k'],['2','tacho10k']]){
  await page.selectOption('#car',car);await page.click('#drive');await page.waitForFunction(()=>redlinePreview.runtime._rl_ui_triangles()>0);
  const textures=await page.evaluate(()=>{const r=redlinePreview.runtime;return Array.from({length:r._rl_ui_batch_count()},(_,i)=>r.UTF8ToString(r._rl_ui_texture(i)))});
  assert.ok(textures.some(t=>t.includes(tacho)),textures.join(','));assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_ui_missing()),0);
  await page.click('#studio');
 }
 await page.click('#drive');await page.waitForFunction(()=>window.redlineDrive?.[6]>450,null,{timeout:30000});
 assert.ok(await page.evaluate(()=>{const r=redlinePreview.runtime;return Array.from({length:r._rl_ui_message_count()},(_,i)=>r.UTF8ToString(r._rl_ui_message(i))).some(s=>s.startsWith('This Lap:'))}));
 await page.keyboard.press('KeyP');await page.waitForFunction(()=>{const r=redlinePreview.runtime;return Array.from({length:r._rl_ui_message_count()},(_,i)=>r.UTF8ToString(r._rl_ui_message(i))).includes('Game Paused')});
 await page.waitForTimeout(800);const paused=await page.evaluate(()=>redlineDrive[6]);await page.waitForTimeout(200);assert.equal(await page.evaluate(()=>redlineDrive[6]),paused);await page.keyboard.press('KeyP');
 await page.keyboard.press('Escape');await page.waitForFunction(()=>redlinePreview.runtime._rl_ui_menu_mode()===1);
 await page.waitForFunction(()=>{const r=redlinePreview.runtime;return Array.from({length:r._rl_ui_message_count()},(_,i)=>r.UTF8ToString(r._rl_ui_message(i))).includes('Are you sure you want to end the game?')});
 // The ORIGINAL escape handler: Exit -> Down -> Cancel -> Enter resumes.
 await page.keyboard.press('ArrowDown');await page.keyboard.press('Enter');assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_ui_menu_mode()),0);assert.equal(await page.evaluate(()=>{const r=redlinePreview.runtime;return r.HEAPF32[r._rl_drive_state()/4+11]}),0);
 // Exit -> Down -> Cancel -> Down -> Retry.
 await page.keyboard.press('Escape');await page.keyboard.press('ArrowDown');await page.keyboard.press('ArrowDown');await page.keyboard.press('Enter');await page.waitForFunction(()=>redlineDrive[6]<75);
 await page.setViewportSize({width:390,height:844});await page.waitForTimeout(250);assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
 const ratio=await page.locator('#canvas').evaluate(c=>c.clientWidth/c.clientHeight);assert.ok(Math.abs(ratio-4/3)<.02);
 assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_ui_missing()),0);
 await page.keyboard.press('Escape');await page.keyboard.press('Enter');await page.waitForFunction(()=>redlinePreview.runtime._rl_ui_triangles()===0);
 assert.deepEqual(errors,[]);console.log('PASS: original UI assets/gauge selection/font/race/pause text, original escape Cancel/Retry/Exit handler, no redesigned HUD, 4:3 mobile layout and GL.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1);});
