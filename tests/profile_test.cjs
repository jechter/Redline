const assert=require('node:assert/strict');
const {Profile,KEY,RULESET,formatFrames}=require('../browser/profile.js');
const catalog={cars:[{source:'500gt.car'},{source:'mini.car'},{source:'diablo.car'}],tracks:[{source:'city2.mapinfo'},{source:'highspeed.mapinfo'}],source_sha256:'a'.repeat(64)};
function memory(){const data=new Map();return {data,getItem:key=>data.has(key)?data.get(key):null,setItem:(key,value)=>data.set(key,value),removeItem:key=>data.delete(key)};}
const store=memory(),profile=new Profile(catalog,()=>store,()=> '2025-01-01T00:00:00Z');
const setup={car:'mini.car',track:'highspeed.mapinfo',reverse:true,opponent:null,demo:false,laps:1};
assert.equal(profile.status,'ready');assert.equal(profile.settings.car,'500gt.car');
assert.ok(profile.setSettings(setup));let reload=new Profile(catalog,()=>store);assert.deepEqual(reload.settings,setup);
for(const frames of [0,-1,NaN,Infinity,1.5,2147483648])assert.equal(profile.recordLap(setup,frames),false);
assert.equal(profile.recordLap(setup,6000,{ai:true}),false);assert.equal(profile.recordLap(setup,6000,{disqualified:true}),false);
assert.equal(profile.recordLap({...setup,demo:true},6000),false);assert.equal(profile.recordLap({...setup,car:'missing.car'},6000),false);
assert.equal(profile.recordLap(setup,6000),true);assert.equal(profile.recordLap(setup,6000),false);assert.equal(profile.recordLap(setup,6100),false);
assert.equal(profile.recordLap(setup,5900),true);reload=new Profile(catalog,()=>store);assert.equal(reload.best(setup).frames,5900);
for(const other of [{reverse:false},{car:'diablo.car'},{track:'city2.mapinfo'},{opponent:'500gt.car'}])assert.equal(reload.best({...setup,...other}),null);
assert.equal(new Profile({...catalog,source_sha256:'b'.repeat(64)},()=>store).best(setup),null);
const raw=JSON.parse(store.getItem(KEY));raw.records[0].ruleset='different-physics';store.setItem(KEY,JSON.stringify(raw));assert.equal(new Profile(catalog,()=>store).best(setup),null);
assert.equal(formatFrames(75),'0:01.00');assert.equal(formatFrames(4500),'1:00.00');assert.equal(formatFrames(1),'0:00.01');
for(const value of ['not json',JSON.stringify({version:999}), 'x'.repeat(131073)]){
  const s=memory();s.setItem(KEY,value);const p=new Profile(catalog,()=>s);assert.equal(p.status,'incompatible');
  p.setSettings(setup);p.recordLap(setup,100);assert.equal(s.getItem(KEY),value);
  assert.ok(p.clear());assert.equal(s.getItem(KEY),null);assert.ok(p.setSettings(setup));
}
const denied=new Profile(catalog,()=>{throw new Error('Denied');});assert.equal(denied.status,'unavailable');
assert.equal(denied.recordLap(setup,6000),true);assert.equal(denied.best(setup).frames,6000);assert.equal(denied.clear(),false);
const quota=memory(),q=new Profile(catalog,()=>quota);q.setSettings(setup);const before=quota.getItem(KEY);quota.setItem=()=>{throw new Error('Quota');};
assert.equal(q.recordLap(setup,5000),true);assert.equal(q.status,'unavailable');assert.equal(q.best(setup).frames,5000);assert.equal(quota.getItem(KEY),before);
const shared=memory(),one=new Profile(catalog,()=>shared),two=new Profile(catalog,()=>shared);one.recordLap(setup,1000);two.recordLap(setup,1100);
assert.equal(new Profile(catalog,()=>shared).best(setup).frames,1000);
shared.setItem('another-app','untouched');two.clear();assert.equal(shared.getItem('another-app'),'untouched');assert.equal(shared.getItem(KEY),null);
assert.equal(typeof RULESET,'string');console.log('PASS: versioned settings, scoped frame-accurate bests, AI/DQ exclusion, invalid input/schema, denied/quota storage, merge and scoped clear.');
// Newly enabled weather must not mix rain times with old daylight records.
{
 const catalog={cars:[{source:'mini.car'}],tracks:[{source:'city2.mapinfo'}],environments:[{source:'daylight.env'},{source:'rain.env'}],source_sha256:'a'.repeat(64)};
 const values=new Map(),storage={getItem:k=>values.get(k)??null,setItem:(k,v)=>values.set(k,v),removeItem:k=>values.delete(k)};
 const p=new Profile(catalog,()=>storage),day={car:'mini.car',track:'city2.mapinfo',reverse:false,opponent:null},rain={...day,environment:'rain.env'};
 assert.ok(p.recordLap(day,7500));assert.ok(p.recordLap(rain,4000));assert.equal(p.best(day).frames,7500);assert.equal(p.best(rain).frames,4000);
 const q=new Profile(catalog,()=>storage);assert.equal(q.best(day).frames,7500);assert.equal(q.best(rain).frames,4000);assert.equal(q.best({...day,environment:'unknown.env'}),null);
 console.log('PASS: optional weather-scoped PBs preserve legacy daylight keys and keep rain records separate across reload.');
}

const gridStore=memory(),gridProfile=new Profile(catalog,()=>gridStore);
const gridSetup={...setup,opponent:'mini.car',opponents:['mini.car','500gt.car','mini.car']};
assert.ok(gridProfile.recordLap(gridSetup,6000));assert.notEqual(gridProfile.best(gridSetup).ruleset,RULESET);assert.equal(gridProfile.best({...setup,opponent:'mini.car'}),null);
assert.equal(gridProfile.best({...gridSetup,opponents:['mini.car','mini.car','500gt.car']}),null);
assert.equal(gridProfile.best({...gridSetup,opponents:['mini.car','500gt.car']}),null);
assert.equal(new Profile(catalog,()=>gridStore).best(gridSetup).frames,6000);
assert.equal(gridProfile.recordLap({...gridSetup,opponents:Array(12).fill('mini.car')},100),false);
assert.equal(gridProfile.recordLap({...gridSetup,opponents:['diablo.car','500gt.car']},100),false);
console.log('PASS: full ordered multi-opponent grids remain distinct from solo, legacy one-AI and other counts/orders across persistence.');

const modeStore=memory(),modeProfile=new Profile(catalog,()=>modeStore);
for(let mode=0;mode<4;mode++)assert.ok(modeProfile.recordLap({...setup,mode},6000-mode*100));
const modeReload=new Profile(catalog,()=>modeStore);for(let mode=0;mode<4;mode++)assert.equal(modeReload.best({...setup,mode}).frames,6000-mode*100);
assert.equal(modeReload.key(setup),modeReload.key({...setup,mode:0}));assert.notEqual(modeReload.best({...setup,mode:1}).ruleset,RULESET);
assert.equal(modeProfile.recordLap({...setup,mode:4},100),false);assert.equal(modeProfile.recordLap({...setup,mode:'1'},100),false);
console.log('PASS: all four modes retain separate PBs across reload, Simulation legacy keys unchanged, invalid modes rejected.');

assert.equal(modeProfile.normalize({...gridSetup,mode:4}).mode,undefined);
