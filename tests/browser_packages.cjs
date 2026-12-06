"use strict";

const assert = require('node:assert/strict');
const {
  chromium
} = require('playwright');
const fs = require('node:fs');
(async () => {
  const browser = await chromium.launch({
    headless: true,
    args: ['--no-sandbox', '--use-angle=swiftshader', '--enable-unsafe-swiftshader']
  });
  try {
    const page = await browser.newPage({
        viewport: {
          width: 1280,
          height: 950
        }
      }),
      errors = [],
      urls = [];
    page.on('pageerror', e => errors.push(e.message));
    page.on('request', r => urls.push(r.url()));
    const base = process.env.REDLINE_URL || 'http://127.0.0.1:8080';
    const ready = async () => {
      await page.waitForFunction(() => window.redlineLoading?.wall || document.querySelector('#error').textContent, null, {
        timeout: 120000
      });
      assert.equal(await page.locator('#error').textContent(), '');
    };
    await page.goto(base);
    await ready();
    const originalHash = await page.evaluate(() => redlinePreview.scene.source_sha256);
    assert.equal(await page.evaluate(() => redlinePreview.runtime._rl_asset_count()), 1623);
    assert.equal(await page.evaluate(() => redlinePreview.runtime._rl_background_active()),0);assert.equal(await page.evaluate(() => redlinePreview.runtime._rl_background_length()),0);
    assert.equal(await page.evaluate(() => redlinePreview.scene.cars.length), 19);
    assert.ok(urls.some(s => s.endsWith('/assets/data.redplug')));
    assert.ok(!urls.some(s => /\/mesh-\d+\.bin/.test(s)));
    const basePrefs = await page.evaluate(() => localStorage.getItem('redline.browser.menu-options.v1'));
    const baseSave = await page.evaluate(() => {
      localStorage.setItem('redline.browser.profile.v1', JSON.stringify({
        version: 1,
        settings: {
          car: 'mini.car',
          track: 'city2.mapinfo',
          laps: 1,
          reverse: false,
          opponent: null,
          demo: false
        },
        records: [{
          car: 'mini.car',
          track: 'city2.mapinfo',
          reverse: false,
          opponent: null,
          frames: 750,
          data: redlinePreview.scene.source_sha256,
          ruleset: RedlineProfile.RULESET,
          updated: 'test'
        }]
      }));
      return localStorage.getItem('redline.browser.profile.v1');
    });
    const report = await page.evaluate(() => redlineLoading.report());
    assert.equal(report.mode, 'original redplug');
    for (const stage of ['package directory validation/mount', 'package decode/read', 'original mip texture upload', 'model parsing/vertex expansion', 'first published menu frame']) assert.ok(report.stages.some(r => r.stage === stage));
    assert.ok(report.wallMs > 0);
    await page.click('#browserTools');
    const download = page.waitForEvent('download');
    await page.click('#downloadLoadProfile');
    const downloaded = await download;
    await downloaded.saveAs('build/proof/loading-profile.json');
    assert.equal(JSON.parse(fs.readFileSync('build/proof/loading-profile.json')).version, 1);
    await page.setInputFiles('#pluginFiles', 'build/proof/fixture.redplug');
    {const generation=await page.evaluate(()=>redlinePreview.generation);await page.click('#applyPlugins');await page.waitForFunction(g=>redlinePreview.generation>g,generation,{timeout:120000});}
    await ready();
    const content = await page.evaluate(() => ({
      cars: redlinePreview.scene.cars.map(c => c.name),
      tracks: redlinePreview.scene.tracks.map(t => t.name),
      source: redlinePreview.scene.source_sha256,
      meshes: Object.values(redlinePreview.scene.meshes).filter(m => m.name === 'plug-test.mdl').map(m => m.groups)
    }));
    assert.equal(await page.evaluate(() => localStorage.getItem('redline.browser.profile.v1')), baseSave);
    assert.equal(await page.evaluate(() => localStorage.getItem('redline.browser.menu-options.v1')), basePrefs);
    assert.equal(content.cars.length, 20);
    assert.equal(content.tracks.length, 20);
    assert.equal(content.cars[1], 'Mini');
    assert.ok(content.cars.includes('Plug-in Mini %n'));
    assert.ok(content.tracks.includes('Plug-in City %s'));
    assert.notEqual(content.source, originalHash);
    assert.equal(content.meshes.length,0); // New plug-in geometry remains lazy.
    const title = async t => {
      await page.waitForFunction(t => redlinePreview.runtime.UTF8ToString(redlinePreview.runtime._rl_menu_title()) === t, t, {
        timeout: 15000
      });
      await page.waitForTimeout(300);
    };
    await page.keyboard.press('Enter');
    await title('Select Map');
    await page.keyboard.press('KeyP');
    await page.waitForTimeout(100);
    for (let i = 0; i < 4; i++) {
      await page.keyboard.press('ArrowDown');
      await page.waitForTimeout(80);
    }
    await page.keyboard.press('Enter');
    await title('Select Gameplay Mode');
    await page.keyboard.press('Enter');
    await title('Select Car');
    await page.keyboard.press('KeyP');
    await page.waitForTimeout(800);
    await page.keyboard.press('Enter');
    await title('Select Opponents');
    for (let i = 0; i < 6; i++) {
      await page.keyboard.press('ArrowDown');
      await page.waitForTimeout(80);
    }
    await page.evaluate(()=>{const r=redlinePreview.runtime,ack=r._rl_menu_ack,start=r._rl_race_start_grid;window.raceStarts=0;r._rl_race_start_grid=(...args)=>{window.raceStarts++;return start(...args);};r._rl_menu_ack=(id,ok)=>{const p=r._rl_menu_request()/4;if(r.HEAP32[p]===1)setTimeout(()=>ack(id,ok),150);else ack(id,ok);};});
    await page.keyboard.press('Enter');
    await page.waitForFunction(() => redlinePreview.runtime._rl_menu_status() === 2 && window.redlineDrive?.[6] > 10, null, {
      timeout: 30000
    });
    assert.equal(await page.evaluate(()=>window.raceStarts),1);
    assert.equal(await page.locator('#car').inputValue(), String(content.cars.indexOf('Plug-in Mini %n')));
    assert.equal(await page.locator('#track').inputValue(), String(content.tracks.indexOf('Plug-in City %s')));
    await page.keyboard.down('ArrowUp');
    await page.waitForFunction(() => redlineDrive[3] > 15, null, {
      timeout: 30000
    });
    await page.keyboard.up('ArrowUp');
    assert.equal(await page.evaluate(() => redlinePreview.runtime._rl_gl_error()), 0);
    assert.equal(await page.evaluate(() => redlinePreview.runtime._rl_ui_missing()), 0);
    assert.equal(await page.evaluate(() => localStorage.getItem('redline.browser.profile.v1')), baseSave);
    assert.equal(await page.evaluate(() => localStorage.getItem('redline.browser.menu-options.v1')), basePrefs);
    const audio = await page.evaluate(async () => {
      await redlineAudio.enable();
      const buffer = await redlineAudio.buffer('plug-engine.wav.ima');
      return buffer?.length || 0;
    });
    assert.ok(audio > 0);
    await page.locator('#canvas').screenshot({
      path: 'build/proof/plugin-race.png'
    });
    await page.evaluate(()=>document.querySelector('#originalMenu').click());
    await page.waitForFunction(()=>redlinePreview.runtime._rl_background_active()===1,null,{timeout:15000});
    await page.click('#browserTools');
    {const generation=await page.evaluate(()=>redlinePreview.generation);await page.click('#clearPlugins');if(await page.evaluate(()=>redlinePreview.runtime._rl_menu_status()===2)){await page.waitForFunction(()=>document.querySelector('#packageDropConfirm').open);await page.click('#acceptPackageDrop');}await page.waitForFunction(g=>redlinePreview.generation>g,generation,{timeout:120000});}
    await ready();
    assert.equal(await page.evaluate(() => redlinePreview.scene.cars.length), 19);
    assert.equal(await page.evaluate(() => redlinePreview.scene.source_sha256), originalHash);
    // The fallback path is explicit and still uses stored mip levels, not generated mipmaps.
    await page.goto(base + '/?forceRGBA=1&profileGPU=1');
    await ready();
    assert.equal(await page.evaluate(() => redlineLoading.report().gpuSynchronization), true);
    assert.ok(await page.evaluate(() => redlineLoading.report().nativeTextureUploads.rgbaLevels > 0));
    assert.equal(await page.evaluate(() => redlinePreview.runtime._rl_gl_error()), 0); // Corrupt plugin texture must fail visibly, never use the stock/prebaked substitute.
    await page.click('#browserTools');
    const bad = Buffer.from(fs.readFileSync('build/proof/fixture.redplug'));
    const slots = bad.readUInt32BE(8);
    for (let i = 0; i < slots; i++) {
      const p = 24 + i * 268,
        name = bad.subarray(p + 12, p + 268).toString().split('\0')[0];
      if (name === 'plug-test.txr') bad.writeUInt32BE(0, bad.readUInt32BE(p) + 4);
    }
    await page.setInputFiles('#pluginFiles', {
      name: 'bad-texture.redplug',
      mimeType: 'application/octet-stream',
      buffer: bad
    });
    {const generation=await page.evaluate(()=>redlinePreview.generation);await page.click('#applyPlugins');await page.waitForFunction(g=>redlinePreview.generation>g,generation,{timeout:120000});}
    await ready();await page.keyboard.press('Enter');await title('Select Map');for(let i=0;i<4;i++){await page.keyboard.press('ArrowDown');await page.waitForTimeout(80);}await page.keyboard.press('Enter');await title('Select Gameplay Mode');await page.keyboard.press('Enter');await title('Select Car');await page.keyboard.press('KeyP');
    await page.waitForFunction(() => document.querySelector('#error').textContent, null, {
      timeout: 60000
    });
    assert.match(await page.locator('#error').textContent(), /cached texture/);
    assert.equal(await page.locator('#clearPlugins').isVisible(), true);
    {const generation=await page.evaluate(()=>redlinePreview.generation);await page.click('#clearPlugins');if(await page.evaluate(()=>redlinePreview.runtime._rl_menu_status()===2)){await page.waitForFunction(()=>document.querySelector('#packageDropConfirm').open);await page.click('#acceptPackageDrop');}await page.waitForFunction(g=>redlinePreview.generation>g,generation,{timeout:120000});}
    await ready();
    assert.deepEqual(errors, []);
    console.log('PASS: direct original redplug, stored mip upload and RGBA fallback, profiled startup/report download, persistent third-party car/model/texture/track/audio, unchanged protected Mini, actual human physics, profile namespace and plugin removal.');
  } finally {
    await browser.close();
  }
})().catch(e => {
  console.error(e);
  process.exit(1);
});
