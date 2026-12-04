const assert=require('node:assert/strict');const{chromium}=require('playwright');
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const base=process.env.REDLINE_URL||'http://127.0.0.1:8080';
 for(const mode of ['denied','unknown','corrupt']){
  const context=await browser.newContext();await context.addInitScript(mode=>{if(mode==='denied')Object.defineProperty(window,'localStorage',{get(){throw new DOMException('Denied','SecurityError')}});else localStorage.setItem('redline.browser.menu-options.v1',mode==='unknown'?'"unknown schema"':'{invalid');},mode);
  const page=await context.newPage();await page.goto(base+'/?packages=0');await page.waitForFunction(()=>window.redlinePreview&&redlinePreview.runtime._rl_menu_status()===1,null,{timeout:60000});assert.equal(await page.locator('#error').textContent(),'');
  if(mode!=='denied'){await page.waitForTimeout(100);assert.equal(await page.evaluate(()=>localStorage.getItem('redline.browser.menu-options.v1')),mode==='unknown'?'"unknown schema"':'{invalid');}await context.close();
 }
 const page=await browser.newPage(),errors=[];page.on('pageerror',e=>errors.push(e.message));await page.goto(base+'/?packages=0');await page.waitForFunction(()=>window.redlinePreview&&redlinePreview.runtime._rl_menu_status()===1,null,{timeout:60000});
 const title=async t=>{await page.waitForFunction(t=>redlinePreview.runtime.UTF8ToString(redlinePreview.runtime._rl_menu_title())===t,t,{timeout:15000});await page.waitForTimeout(300)};
 await title('');await page.keyboard.press('Enter');await title('Select Map');for(let i=0;i<4;i++)await page.keyboard.press('ArrowDown');await page.keyboard.press('Enter');await title('Select Gameplay Mode');await page.keyboard.press('Enter');await title('Select Car');
 const file=await page.evaluate(()=>{const s=redlinePreview.scene;return s.meshes[s.cars[1].variants[1][0].mesh].file});await page.route('**/assets/'+file,r=>r.fulfill({status:404,body:'test missing paint mesh'}));
 await page.keyboard.press('ArrowLeft');await page.waitForFunction(()=>redlinePreview.runtime._rl_menu_status()===-1,null,{timeout:15000});assert.match(await page.locator('#error').textContent(),/Missing asset|request failed/);assert.deepEqual(errors,[]);
 console.log('PASS: denied/unknown/corrupt menu-option storage stays usable/non-destructive; failed paint fetch stops original menu cleanly with an explicit error.');
}finally{await browser.close()}})().catch(e=>{console.error(e);process.exit(1)});
