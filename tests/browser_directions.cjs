const assert=require('node:assert/strict');
const {chromium}=require('playwright');
(async()=>{
  const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try{
    const page=await browser.newPage({viewport:{width:1280,height:900}}),errors=[],requests=[];
    page.on('pageerror',e=>errors.push(e.message));page.on('request',r=>{if(/\/assets\//.test(r.url()))requests.push(r.url());});
    await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?race=1&reverse=1');
    await page.waitForFunction(()=>window.redlineRace?.[20]===1,null,{timeout:60000});
    assert.equal(await page.locator('#direction').inputValue(),'1');assert.match(await page.locator('#title').innerText(),/Reverse/);
    assert.ok(await page.evaluate(()=>redlinePreview.runtime._rl_ui_triangles()>0));
    const x=await page.evaluate(()=>redlineDrive[0]);
    await page.keyboard.down('KeyW');await page.waitForFunction(()=>redlineDrive[6]>650,null,{timeout:30000});await page.keyboard.up('KeyW');
    assert.ok(await page.evaluate(x=>redlineDrive[0]<x-5&&redlineDrive[3]>15&&redlineDrive[5]>=1&&redlineRace[3]>0,x));
    await page.click('#pauseDrive');
    const paused=await page.evaluate(()=>{const r=redlinePreview.runtime,p=r._rl_drive_state()/4;return r.HEAPF32[p+6];});
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_race_start_direction(0,1,-1,0,2)),0);
    await page.waitForTimeout(100);
    assert.equal(await page.evaluate(()=>{const r=redlinePreview.runtime,p=r._rl_drive_state()/4;return r.HEAPF32[p+6];}),paused);
    const downloads=requests.length;
    await page.selectOption('#direction','0');await page.waitForFunction(()=>redlineRace[20]===0&&redlineDrive[6]<75);
    assert.equal(await page.evaluate(()=>redlineRace[2]),0);
    assert.doesNotMatch(await page.locator('#title').innerText(),/Reverse/);assert.equal(await page.evaluate(()=>redlineRace[20]),0);
    assert.equal(requests.length,downloads);
    await page.selectOption('#opponent','1');await page.waitForFunction(()=>redlineRace[12]===2&&!document.querySelector('#direction').disabled);const opponentDownloads=requests.length;await page.selectOption('#direction','1');
    await page.waitForFunction(()=>redlineRace[20]===1&&redlineRace[12]===2&&redlineDrive[6]>650,null,{timeout:30000});
    assert.ok(await page.evaluate(()=>redlineRace[16]>15));assert.equal(requests.length,opponentDownloads);
    await page.selectOption('#track','1');await page.waitForFunction(()=>redlinePreview.runtime._rl_selected_track()===1&&!document.querySelector('#track').disabled);
    await page.waitForFunction(()=>redlineRace[20]===1&&redlineDrive[6]<75);
    assert.equal(await page.locator('#direction').inputValue(),'1');
    await page.click('#restartDrive');await page.waitForFunction(()=>redlineRace[20]===1&&redlineRace[2]===0&&redlineDrive[6]<75);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
    assert.equal(await page.locator('#error').innerText(),'');assert.deepEqual(errors,[]);
    await page.setViewportSize({width:390,height:844});await page.waitForTimeout(100);
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    console.log('PASS: reverse deep link/HUD, real forward-gear driving in reverse track direction, normal/reverse reset, AI opponent, invalid direction preservation, no direction-only downloads, track change retention and mobile layout.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
