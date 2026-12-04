// Run against the HTTP server with Playwright available on NODE_PATH.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const base=process.env.REDLINE_URL||'http://127.0.0.1:8080';
async function loaded(page,url=base){const diagnostic=new URL(url);diagnostic.searchParams.set('diagnostics','1');diagnostic.searchParams.set('packages','0');await page.goto(diagnostic.href);await page.waitForFunction(()=>window.redlinePreview,null,{timeout:60000});}
async function selected(page,index){await page.selectOption('#track',String(index));await page.waitForFunction(i=>redlinePreview.runtime._rl_selected_track()===i&&!document.querySelector('#track').disabled,index,{timeout:60000});}
async function frame(page){return page.evaluate(()=>{const r=redlinePreview.runtime,p=r._rl_drive_state()/4;return p?r.HEAPF32[p+6]:-1;});}
async function uniqueFile(page,index){return page.evaluate(index=>{
  const s=redlinePreview.scene,other=index===0?1:0;
  const shared=new Set([...s.cars.flatMap(c=>c.objects),...s.tracks[other].objects].map(o=>o.mesh));
  const key=s.tracks[index].objects.map(o=>o.mesh).find(k=>!shared.has(k));return s.meshes[key].file;
},index);}
async function exclusiveFiles(page,index){return page.evaluate(index=>{
  const s=redlinePreview.scene;
  const files=objects=>{const out=new Set();for(const obj of objects){const mesh=s.meshes[obj.mesh];out.add(mesh.file);for(const g of mesh.groups)for(const id of [g.texture,g.light])if(id>=0)out.add(s.textures[id].file);}return out;};
  const cars=s.cars.flatMap(c=>c.objects),other=files([...cars,...s.tracks[1-index].objects]);
  return [...files([...cars,...s.tracks[index].objects])].filter(file=>!other.has(file));
},index);}
(async()=>{
  const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try{
    const context=await browser.newContext({viewport:{width:1280,height:900}}),page=await context.newPage();
    const errors=[],requests=[];page.on('pageerror',e=>errors.push(e.message));page.on('request',r=>requests.push(r.url()));
    await loaded(page);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_track_count()),2);
    const missing=await uniqueFile(page,1),loopFiles=await exclusiveFiles(page,1);
    assert.ok(loopFiles.length>20);assert.equal(requests.some(url=>loopFiles.some(file=>url.endsWith('/'+file))),false);
    assert.ok(await page.evaluate(()=>redlinePreview.runtime._rl_track_draw_count(0)>0&&redlinePreview.runtime._rl_track_draw_count(1)===0));
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_select_track(99)),-1);
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_selected_track()),0);
    await selected(page,1);assert.equal(requests.some(url=>url.endsWith('/'+missing)),true);
    for(const file of loopFiles)assert.ok(requests.some(url=>url.endsWith('/'+file)),file);
    await page.click('#city');assert.match(await page.locator('#title').innerText(),/High Speed Loop/);
    await page.click('#focusProbe');assert.ok(await page.evaluate(()=>redlineProbe.every(Number.isFinite)&&Math.abs(redlineProbe[1])<.01));
    assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
    const draws=await page.evaluate(()=>[0,1].map(i=>redlinePreview.runtime._rl_track_draw_count(i)));
    await page.click('#drive');await page.waitForFunction(()=>window.redlineDrive?.[6]>100);
    assert.ok(await page.evaluate(()=>redlinePreview.runtime._rl_ui_triangles()>0));
    assert.match(await page.locator('#lap').innerText(),/1 \/ 3/);
    const before=requests.length;await selected(page,0);assert.ok((await frame(page))<75);
    await selected(page,1);await selected(page,0);
    assert.equal(requests.length,before); // Both track GPU/resource caches are warm.
    assert.deepEqual(await page.evaluate(()=>[0,1].map(i=>redlinePreview.runtime._rl_track_draw_count(i))),draws);
    await page.setViewportSize({width:390,height:844});await page.waitForTimeout(100);
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));assert.deepEqual(errors,[]);
    await context.close();

    const retryContext=await browser.newContext(),retry=await retryContext.newPage();
    await loaded(retry);const file=await uniqueFile(retry,1);
    const route='**/assets/'+file;await retry.route(route,r=>r.fulfill({status:404,body:'missing track mesh'}));
    await retry.click('#drive');await retry.waitForFunction(()=>window.redlineDrive?.[6]>100);await retry.click('#pauseDrive');
    const stopped=await frame(retry);await retry.selectOption('#track','1');
    await retry.waitForFunction(()=>document.querySelector('#error').textContent.includes('Track load failed')&&!document.querySelector('#track').disabled,null,{timeout:60000});
    assert.equal(await retry.evaluate(()=>redlinePreview.runtime._rl_selected_track()),0);
    assert.equal(await retry.locator('#track').inputValue(),'0');assert.equal(await frame(retry),stopped);
    assert.equal(await retry.evaluate(()=>redlinePreview.runtime._rl_track_draw_count(1)),0);
    await retry.unroute(route);await selected(retry,1);
    assert.equal(await retry.locator('#error').innerText(),'');assert.ok((await frame(retry))<75);
    assert.equal(await retry.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
    await retryContext.close();

    const directContext=await browser.newContext(),direct=await directContext.newPage(),directRequests=[];
    direct.on('request',r=>directRequests.push(r.url()));await loaded(direct,base+'/?track=1&race=1&demo=1');
    await direct.waitForFunction(()=>window.redlineRace?.[15]===1);
    const cityFiles=await exclusiveFiles(direct,0);assert.equal(directRequests.some(url=>cityFiles.some(file=>url.endsWith('/'+file))),false);
    assert.equal(await direct.locator('#track').inputValue(),'1');assert.equal(await direct.evaluate(()=>redlinePreview.runtime._rl_selected_track()),1);
    await direct.waitForFunction(()=>redlineDrive[6]>650,null,{timeout:30000});assert.ok(await direct.evaluate(()=>redlineDrive[3]>15&&redlineDrive[7]>=2));
    assert.equal(await direct.locator('#error').innerText(),'');await directContext.close();
    console.log('PASS: lazy track fetch/shared GPU cache, High Speed inspection/contact/driving, repeated race-world switches, no duplicate draws/downloads, failure rollback/retry, direct-track bootstrap and mobile layout.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
