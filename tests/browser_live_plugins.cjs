'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),{chromium}=require('playwright');
// All fixture entries use the original uncompressed envelope; rebuild offsets
// when changing definition lengths, rather than truncating packed content.
function variant(changes){
 const input=fs.readFileSync('build/proof/fixture.redplug'),entries=[];
 for(let i=0;i<input.readUInt32BE(8);i++){
  const p=24+i*268,name=input.subarray(p+12,p+268).toString().split('\0')[0];
  let bytes=input.subarray(input.readUInt32BE(p)+4,input.readUInt32BE(p)+input.readUInt32BE(p+8));
  if(name==='plug-mini.car'){let text=bytes.toString('latin1');for(const [field,value]of Object.entries(changes))text=text.replace(new RegExp('^'+field+'[^\\r\\n]*','gm'),field+' '+value);bytes=Buffer.from(text,'latin1');}
  entries.push({name,bytes});
 }
 const header=Buffer.alloc(24+268*entries.length);input.copy(header,0,0,24);let offset=header.length;const payloads=[];
 for(const [i,{name,bytes}]of entries.entries()){const p=24+i*268;header.writeUInt32BE(offset,p);header.writeUInt32BE(bytes.length,p+4);header.writeUInt32BE(bytes.length+4,p+8);header.write(name,p+12);payloads.push(Buffer.from([1,0,0,0]),bytes);offset+=bytes.length+4;}
 return Buffer.concat([header,...payloads]);
}
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader']});try{
 const context=await browser.newContext({viewport:{width:1280,height:950}}),page=await context.newPage(),errors=[],urls=[];page.on('pageerror',e=>errors.push(e.message));page.on('request',r=>urls.push(r.url()));
 await page.goto(process.env.REDLINE_URL||'http://127.0.0.1:8080');await page.waitForFunction(()=>window.redlinePreview?.generation===1,null,{timeout:120000});
 let navigations=0;page.on('framenavigated',f=>{if(f===page.mainFrame())navigations++});
 const baseHash=await page.evaluate(()=>{window.originalRuntime=redlinePreview.runtime;window.originalCanvas=document.querySelector('#canvas');window.originalAudio=redlineAudio;return redlinePreview.scene.source_sha256;});
 const gen=()=>page.evaluate(()=>redlinePreview.generation);
 const wait=async g=>{await page.waitForFunction(g=>redlinePreview.generation>g&&!document.body.inert,g,{timeout:120000});assert.equal(await page.locator('#error').textContent(),'');assert.ok(await page.evaluate(()=>redlinePreview.runtime===originalRuntime&&document.querySelector('#canvas')===originalCanvas&&redlineAudio===originalAudio));};
 const picker=async(buffer,name='fixture.redplug')=>{if(!await page.locator('#applyPlugins').isVisible())await page.click('#browserTools');await page.setInputFiles('#pluginFiles',{name,mimeType:'application/octet-stream',buffer});await page.click('#applyPlugins');};
 await picker(fs.readFileSync('build/proof/fixture.redplug'));await wait(1);
 const firstHash=await page.evaluate(()=>redlinePreview.scene.source_sha256);assert.notEqual(firstHash,baseHash);
 // Replace the same package slot without a navigation; do not retain its old parsed definition.
 let g=await gen();await picker(variant({carName:'"Live updated Mini"'}),'FIXTURE.REDPLUG');await wait(g);
 assert.ok(await page.evaluate(()=>redlinePreview.scene.cars.some(c=>c.name==='Live updated Mini')));
 const updatedHash=await page.evaluate(()=>redlinePreview.scene.source_sha256);assert.notEqual(updatedHash,firstHash);
 // Import while the original Controls dialog is waiting for a key capture.
 const key=async code=>{const before=await page.evaluate(()=>{const r=redlinePreview.runtime;return r.HEAP32[r._rl_menu_input_trace()/4+1]});await page.keyboard.press(code);await page.waitForFunction(n=>{const r=redlinePreview.runtime;return r.HEAP32[r._rl_menu_input_trace()/4+1]>n},before);await page.waitForTimeout(70);};
 const choose=async selection=>{for(let i=0;i<20;i++){if(await page.evaluate(()=>redlinePreview.runtime._rl_menu_selection())===selection){await key('Enter');return;}await key('ArrowDown');}throw new Error('Unreachable menu selection');};
 const title=async value=>page.waitForFunction(t=>redlinePreview.runtime.UTF8ToString(redlinePreview.runtime._rl_menu_title())===t,value);
 await page.locator('#canvas').focus();await choose(4);await title('Options');await choose(1);await title('Controls');await key('Enter');await page.waitForFunction(()=>bindingCapture!==null);
 g=await gen();await picker(variant({carName:'"Live updated Mini"'}),'FIXTURE.REDPLUG');await wait(g);assert.equal(await page.evaluate(()=>bindingCapture),null);
 // Activation fails after directory validation and after the old native namespace
 // has stopped: both the running catalog and persisted list must recover.
 g=await gen();await picker(variant({numWheels:'999'}),'bad-shape.redplug');
 await page.waitForFunction(()=>document.querySelector('#pluginStatus').textContent.includes('Invalid car shape')&&!document.body.inert,null,{timeout:120000});
 assert.ok(await gen()>g);assert.equal(await page.evaluate(()=>redlinePreview.scene.source_sha256),updatedHash);
 assert.deepEqual(await page.evaluate(async()=>Array.from(await RedlinePackages.stored(),f=>f.name)),['FIXTURE.REDPLUG']);
 assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_menu_status()),1);
 // Failed imports do not overwrite a newer transaction from another writer.
 assert.ok(await page.evaluate(async()=>{const current=await RedlinePackages.stored();try{await RedlinePackages.activate(current,true,async()=>{await RedlinePackages.install([new File([current[0]],'newer.redplug')]);throw new Error('injected activation failure');});}catch(e){return e.message.includes('newer plug-in install')&&(await RedlinePackages.stored()).length===2;}return false;}));
 // Native schedulers/parsed arenas/catalog indices must be rebuildable repeatedly.
 for(let i=0;i<2;i++){
  if(!await page.locator('#clearPlugins').isVisible())await page.click('#browserTools');g=await gen();await page.click('#clearPlugins');await wait(g);
  assert.equal(await page.evaluate(()=>redlinePreview.scene.source_sha256),baseHash);assert.equal(await page.locator('#car option').count(),19);assert.equal(await page.locator('#opponentCount option').count(),11);assert.equal(await page.evaluate(()=>redlinePreview.runtime._rl_gl_error()),0);
  if(i===0){g=await gen();await picker(fs.readFileSync('build/proof/fixture.redplug'));await wait(g);}
 }
 assert.equal(navigations,0);assert.equal(urls.filter(u=>u.endsWith('/assets/data.redplug')).length,1);assert.equal(urls.filter(u=>u.includes('redline.wasm')).length,1);assert.deepEqual(errors,[]);
 await page.locator('#canvas').screenshot({path:'build/proof/live28-menu.png'});
 // Removing a saved plug-in must also recover a content-related startup
 // failure (before the normal preview/monitor loops were ever published).
 await page.evaluate(async data=>{await RedlinePackages.save([new File([Uint8Array.from(atob(data),c=>c.charCodeAt(0))],'bad-startup.redplug')]);},variant({numWheels:'999'}).toString('base64'));
 const recovery=await page.context().newPage();recovery.on('pageerror',e=>errors.push(e.message));await recovery.goto(process.env.REDLINE_URL||'http://127.0.0.1:8080');await recovery.waitForFunction(()=>document.querySelector('#error').textContent.includes('Invalid car shape'),null,{timeout:120000});await recovery.click('#clearPlugins');await recovery.waitForFunction(()=>window.redlinePreview?.generation===1&&!document.body.inert,null,{timeout:120000});assert.equal(await recovery.locator('#error').textContent(),'');assert.equal(await recovery.evaluate(()=>redlinePreview.scene.source_sha256),baseHash);
 await recovery.locator('#canvas').focus();await recovery.keyboard.press('Enter');await recovery.waitForFunction(()=>redlinePreview.runtime.UTF8ToString(redlinePreview.runtime._rl_menu_title())==='Select Map');await recovery.keyboard.press('Escape');await recovery.waitForFunction(()=>redlinePreview.runtime.UTF8ToString(redlinePreview.runtime._rl_menu_title())==='');assert.deepEqual(errors,[]);await recovery.close();
 console.log('PASS: live picker replacement, same-name updated definitions/hash, failed activation catalog/storage rollback, newer writer protection, binding-capture cancellation, startup-error recovery, repeated removal/reinstall, stable WASM/canvas/audio, no navigation or archive/WASM refetch.');
}finally{await browser.close()}})().catch(e=>{console.error(e);process.exit(1)});
