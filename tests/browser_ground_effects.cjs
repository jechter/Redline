const assert=require('node:assert/strict');const{chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const page=await browser.newPage({viewport:{width:1280,height:900}}),errors=[];
 page.on('pageerror',e=>errors.push(e.message));page.on('console',m=>{if(/Shader:/.test(m.text()))errors.push(m.text());});
 await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?race=1');await page.waitForFunction(()=>window.redlineDrive,null,{timeout:60000});
 await page.waitForFunction(()=>redlinePreview.runtime._rl_shadow_count()===1);
 await page.keyboard.down('ArrowUp');await page.waitForFunction(()=>redlinePreview.runtime._rl_skid_count()>0,null,{timeout:25000});
 const firstFrame=await page.evaluate(()=>window.redlineDrive[6]);
 await page.waitForFunction(frame=>window.redlineDrive[6]>=frame+135,firstFrame,{timeout:15000});
 await page.keyboard.up('ArrowUp');await page.click('#pauseDrive');
 // Keep the real launch-slip marks in view (a faster car can leave them behind).
 await page.evaluate(()=>redlinePreview.runtime._rl_camera(101,0,1.0,50,0,0,0));await page.waitForTimeout(1000);
 const count=await page.evaluate(()=>redlinePreview.runtime._rl_skid_count());assert.ok(count>0&&count<=512);
 assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_skid_draw_count()),count);
 await page.waitForTimeout(350);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_skid_count()),count);
 const before=await page.locator('#canvas').screenshot();await page.locator('#shadowsEnabled').uncheck();await page.waitForFunction(()=>redlinePreview.runtime._rl_shadow_count()===0);
 const after=await page.locator('#canvas').screenshot();assert.notDeepEqual(before,after,'stencil shadow must change actual rendered pixels');
 await page.locator('#shadowsEnabled').check();await page.waitForFunction(()=>redlinePreview.runtime._rl_shadow_count()===1);
 const withMarks=await page.locator('#canvas').screenshot();
 await page.locator('#tracksEnabled').uncheck();await page.waitForTimeout(200);const withoutMarks=await page.locator('#canvas').screenshot();assert.notDeepEqual(withMarks,withoutMarks,'skid strips must change rendered pixels');assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_skid_count()),0);await page.locator('#tracksEnabled').check();
 await page.click('#restartDrive');assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_skid_count()),0);
 await page.selectOption('#opponent','1');await page.waitForFunction(()=>redlinePreview.runtime._rl_shadow_count()===2);
 assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
 await page.click('#studio');assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_skid_count()),0);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_shadow_count()),0);
 await page.setViewportSize({width:390,height:844});assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));assert.deepEqual(errors,[]);
 console.log('PASS: real keyboard slip emits/draws persistent bounded skid marks, pause/toggle/reset cleanup, visible stencil-shadow pixels, two-car shadows, GL and mobile layout.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1);});
