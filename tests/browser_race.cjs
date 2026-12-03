// Extended real-time browser acceptance (~85 s). No teleports or fast-tick API.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
(async()=>{
  const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try{
    const page=await browser.newPage({viewport:{width:1280,height:900}});const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    await page.goto((process.env.REDLINE_URL||'http://127.0.0.1:8080')+'/?race=1&demo=1&track='+encodeURIComponent(process.env.REDLINE_TRACK||'0')+'&reverse='+encodeURIComponent(process.env.REDLINE_REVERSE||'0'));
    await page.waitForFunction(()=>window.redlineRace?.[15]===1,null,{timeout:60000});
    await page.selectOption('#laps','1');
    await page.waitForFunction(()=>redlineRace[4]===1||document.querySelector('#error').textContent,null,{timeout:180000});
    assert.equal(await page.locator('#error').innerText(),'');assert.deepEqual(errors,[]);
    const result=await page.evaluate(()=>({race:redlineRace,drive:redlineDrive}));
    assert.equal(result.race[20],Number(process.env.REDLINE_REVERSE||0));
    assert.equal(result.race[4],1);assert.equal(result.race[2],1);assert.equal(result.race[19],0);
    assert.ok(result.race[6]>50&&result.race[6]<160);
    assert.match(await page.locator('#raceResult').innerText(),/Finished/);
    assert.equal(await page.locator('#personalBest').innerText(),'—');
    assert.equal(await page.evaluate(()=>JSON.parse(localStorage.getItem(RedlineProfile.KEY)).records.length),0);
    assert.equal(await page.locator('#countdown').innerText(),'Finished');
    await page.waitForFunction(()=>{const r=redlinePreview.runtime;return Array.from({length:r._rl_ui_message_count()},(_,i)=>r.UTF8ToString(r._rl_ui_message(i))).includes('Best Drivers:')});
    await page.waitForTimeout(800);await page.locator('#canvas').screenshot({path:'build/proof/original-ui-results.png'});
    const frame=await page.evaluate(()=>{let p=redlinePreview.runtime._rl_drive_state()/4;return redlinePreview.runtime.HEAPF32[p+6];});
    await page.waitForTimeout(500);
    assert.equal(await page.evaluate(()=>{let p=redlinePreview.runtime._rl_drive_state()/4;return redlinePreview.runtime.HEAPF32[p+6];}),frame);
    await page.click('#restartDrive');
    await page.waitForFunction(()=>!redlineRace[4]&&redlineRace[2]===0&&redlineDrive[6]<75);
    assert.equal(await page.locator('#raceResult').isVisible(),false);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
    console.log(`PASS: real-time Chromium original-AI full lap on track ${process.env.REDLINE_TRACK||0} (reverse=${process.env.REDLINE_REVERSE||0}), no recovery, finish HUD/frozen clock/restart (${result.race[6].toFixed(3)} s simulated).`);
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
