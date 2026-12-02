// Run with Playwright available on NODE_PATH. Server must already be running.
const assert = require('node:assert/strict');
const { chromium } = require('playwright');
(async () => {
  const browser = await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try {
    const page = await browser.newPage({viewport:{width:1280,height:900}});
    const errors=[];page.on('pageerror',e=>errors.push(e.message));
    const base=process.env.REDLINE_URL||'http://127.0.0.1:8080';
    await page.goto(base);
    await page.waitForFunction(()=>window.redlinePreview, null, {timeout:60000});
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_definition_count()),108);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_asset_count()),1623);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_car_value(0,0)),1528);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_car_value(0,1)),264723);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_car_value(0,3)),4);
    assert.equal(await page.locator('#mass').innerText(),'1,528 kg');
    for (const [id,name] of [['0','Mustang'],['1','Mini'],['2','Diablo']]) {
      await page.selectOption('#car',id);
      assert.match(await page.locator('#title').innerText(),new RegExp(name,'i'));
      assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
    }
    await page.selectOption('#car','0');
    const before=await page.locator('canvas').screenshot();
    await page.mouse.move(400,400);await page.mouse.down();await page.mouse.move(530,460,{steps:6});await page.mouse.up();
    await page.waitForTimeout(100);
    const after=await page.locator('canvas').screenshot();assert.notDeepEqual(before,after);
    await page.click('#reset');
    await page.click('#city');assert.match(await page.locator('#title').innerText(),/City Short Circuit/);
    await page.click('#focusProbe');
    assert.ok(await page.evaluate(()=>redlineProbe.length===10&&redlineProbe.every(Number.isFinite)&&redlineProbe[4]>0));
    assert.match(await page.locator('#ground').innerText(),/m$/);
    await page.locator('#probe').evaluate(input=>{input.value='170.5';input.dispatchEvent(new Event('input',{bubbles:true}));});
    assert.equal(await page.locator('#probeIndex').innerText(),'170.5');
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_road_probe(-1)),0);
    await page.click('#reset');
    await page.click('#rotate');await page.waitForTimeout(300);await page.click('#rotate');
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
    const frame=await page.evaluate(()=>redlinePreview.runtime._rl_frames());
    await page.waitForTimeout(300);assert.ok(await page.evaluate(()=>redlinePreview.runtime._rl_frames())>frame);
    await page.setViewportSize({width:390,height:844});
    await page.waitForTimeout(100);
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    assert.equal(await page.locator('#error').innerText(),'');assert.deepEqual(errors,[]);
    const bad=await browser.newPage();
    await bad.route('**/assets/scene.json',r=>r.fulfill({status:404,body:'missing'}));
    await bad.goto(base);await bad.waitForFunction(()=>document.querySelector('#error').textContent);
    assert.match(await bad.locator('#error').innerText(),/manifest missing/);
    console.log('PASS: original parser (108 definitions / 1623 references), typed car specs, road-contact probe, 3 cars, city, orbit/reset, advancing WASM frames, GL errors, mobile layout, missing-manifest error.');
  } finally {await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
