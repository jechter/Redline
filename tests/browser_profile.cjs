const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const base=process.env.REDLINE_URL||'http://127.0.0.1:8080',key='redline.browser.profile.v1';
async function loaded(page,url=base){const diagnostic=new URL(url);diagnostic.searchParams.set('diagnostics','1');await page.goto(diagnostic.href);await page.waitForFunction(()=>window.redlinePreview,null,{timeout:60000});}
// Controlled read-only telemetry fixture: exercises UI capture/storage, not a
// claim of physically driving a lap. Native tests cover actual timestamp access.
async function fixture(page,frames,{ai=false,dq=false}={}){
  await page.evaluate(({frames,ai,dq})=>{
    const r=redlinePreview.runtime,ptr=r._malloc(84),reverse=Number(document.querySelector('#direction').value);
    const values=[2,3,1,1,0,Number(dq),85,0,99,99,81,64,1,1,-1,Number(ai),0,0,0,0,reverse];r.HEAPF32.set(values,ptr/4);
    window.fixture={ptr,state:r._rl_race_state,lap:r._rl_record_lap_frames};
    r._rl_race_state=()=>ptr;r._rl_record_lap_frames=lap=>lap===1?frames:0;
  },{frames,ai,dq});await page.waitForTimeout(250);
}
async function restore(page){await page.evaluate(()=>{const r=redlinePreview.runtime,f=window.fixture;r._rl_race_state=f.state;r._rl_record_lap_frames=f.lap;r._free(f.ptr);delete window.fixture;});}
(async()=>{
  const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try{
    const context=await browser.newContext(),page=await context.newPage(),errors=[];page.on('pageerror',e=>errors.push(e.message));
    await loaded(page);await page.selectOption('#car','2');await page.selectOption('#track','1');
    await page.waitForFunction(()=>redlinePreview.runtime._rl_selected_track()===1&&!document.querySelector('#track').disabled);
    await page.click('#drive');for(const [id,value] of [['laps','1'],['direction','1'],['opponent','1'],['driver','1']])await page.selectOption('#'+id,value);
    await loaded(page);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_drive_state()),0);
    for(const [id,value] of [['track','1'],['car','2'],['laps','1'],['direction','1'],['opponent','1'],['driver','1']])assert.equal(await page.locator('#'+id).inputValue(),value);
    await loaded(page,base+'/?track=0&car=0&laps=3&reverse=0&opponent=-1&demo=0');
    for(const [id,value] of [['track','0'],['car','0'],['laps','3'],['direction','0'],['opponent','-1'],['driver','0']])assert.equal(await page.locator('#'+id).inputValue(),value);
    await page.click('#drive');await fixture(page,6001);
    assert.equal(await page.locator('#personalBest').innerText(),'1:20.01');
    let saved=await page.evaluate(k=>JSON.parse(localStorage.getItem(k)),key);assert.equal(saved.records[0].frames,6001);assert.equal(saved.records.length,1);
    await restore(page);await page.click('#restartDrive');await fixture(page,6100);assert.equal(await page.locator('#personalBest').innerText(),'1:20.01');await restore(page);
    await page.click('#restartDrive');await fixture(page,5900);assert.equal(await page.locator('#personalBest').innerText(),'1:18.67');await restore(page);
    for(const flags of [{ai:true},{dq:true}]){await page.click('#restartDrive');await fixture(page,1000,flags);assert.equal(await page.locator('#personalBest').innerText(),'1:18.67');await restore(page);}
    await loaded(page);assert.equal(await page.locator('#personalBest').innerText(),'1:18.67');
    await page.click('#drive');await page.selectOption('#direction','1');assert.equal(await page.locator('#personalBest').innerText(),'—');
    await page.selectOption('#direction','0');assert.equal(await page.locator('#personalBest').innerText(),'1:18.67');
    await fixture(page,5000);await page.evaluate(()=>localStorage.setItem('another-app','keep'));
    page.once('dialog',dialog=>dialog.accept());await page.click('#clearSaves');await page.waitForTimeout(300);
    assert.equal(await page.locator('#personalBest').innerText(),'—');assert.equal(await page.evaluate(k=>localStorage.getItem(k),key),null);
    assert.equal(await page.evaluate(()=>localStorage.getItem('another-app')),'keep');await restore(page);
    await loaded(page);assert.equal(await page.locator('#car').inputValue(),'0');assert.equal(await page.locator('#personalBest').innerText(),'—');
    assert.deepEqual(errors,[]);await context.close();

    for(const mode of ['denied','quota','corrupt']){
      const c=await browser.newContext(),p=await c.newPage();
      await p.addInitScript(({key,mode})=>{
        if(mode==='denied')Object.defineProperty(window,'localStorage',{get(){throw new DOMException('Denied','SecurityError');}});
        if(mode==='quota'){const original=Storage.prototype.setItem;Storage.prototype.setItem=function(k,v){if(k===key)throw new DOMException('Quota','QuotaExceededError');return original.call(this,k,v);};}
        if(mode==='corrupt')localStorage.setItem(key,'not-json');
      },{key,mode});
      await loaded(p);await p.click('#drive');await fixture(p,6000);
      assert.equal(await p.locator('#personalBest').innerText(),'1:20.00');assert.match(await p.locator('#saveStatus').innerText(),/Session only/);
      assert.equal(await p.locator('#error').innerText(),'');
      if(mode==='corrupt')assert.equal(await p.evaluate(k=>localStorage.getItem(k),key),'not-json');
      await restore(p);await c.close();
    }
    console.log('PASS: saved settings/reload and URL precedence; scoped exact-frame PB capture/improvements; AI/DQ exclusion; clear without immediate re-save; denied/quota/corrupt storage keep the app usable.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
