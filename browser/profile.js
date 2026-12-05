// Browser-owned local profile, intentionally separate from legacy config.cfg.
// Local personal times are informational, not verified leaderboard submissions.
(function(root,factory){if(typeof module==='object'&&module.exports)module.exports=factory();else root.RedlineProfile=factory();})(globalThis,()=>{
  'use strict';
  const KEY='redline.browser.profile.v1',VERSION=1,RULESET='sim75-auto-v1',FPS=75;
  const MAX_BYTES=131072,MAX_RECORDS=256,MAX_FRAMES=2147483647;
  const object=value=>value!==null&&typeof value==='object'&&!Array.isArray(value);
  const framesValid=frames=>Number.isInteger(frames)&&frames>0&&frames<=MAX_FRAMES;
  function formatFrames(frames){
    const cs=Math.round(frames*100/FPS);
    return Math.floor(cs/6000)+':'+String(Math.floor(cs/100)%60).padStart(2,'0')+'.'+String(cs%100).padStart(2,'0');
  }
  class Profile {
    constructor(catalog,storage=()=>globalThis.localStorage,now=()=>new Date().toISOString()){
      this.cars=catalog.cars.map(c=>c.source);this.tracks=catalog.tracks.map(t=>t.source);this.sha=catalog.source_sha256;this.environments=catalog.environments?.map(e=>e.source)||['daylight.env'];this.multiWeather=this.environments.length>1;
      if(!this.cars.length||!this.tracks.length||!/^[a-f0-9]{64}$/.test(this.sha))throw new Error('Invalid profile catalog');
      this.storage=storage;this.now=now;this.reload();
    }
    defaults(){return {car:this.cars[0],track:this.tracks[0],laps:3,reverse:false,opponent:null,demo:false,...(this.multiWeather?{environment:'daylight.env'}:{})};}
    normalize(value){
      const v=object(value)?value:{},d=this.defaults();
      return {car:this.cars.includes(v.car)?v.car:d.car,track:this.tracks.includes(v.track)?v.track:d.track,
        laps:v.laps===1||v.laps===3?v.laps:3,reverse:v.reverse===true,
        opponent:this.cars.includes(v.opponent)?v.opponent:null,...(Number.isInteger(v.mode)&&v.mode>=1&&v.mode<=3?{mode:v.mode}:{}),...(this.gridValid(v)&&v.opponents?this.gridFields(v):{}),demo:v.demo===true,...(this.multiWeather?{environment:this.environments.includes(v.environment)?v.environment:'daylight.env'}:{})};
    }
    ruleset(s){return (s.opponents?RULESET+'-grid22':RULESET)+((s.mode||0)?'-mode23-'+s.mode:'');}
    gridValid(s){return s.opponents===undefined||(Array.isArray(s.opponents)&&s.opponents.length>=2&&s.opponents.length<=11&&s.opponents.every(c=>this.cars.includes(c))&&s.opponents[0]===s.opponent);}
    gridFields(s){return {...(s.opponents?{opponents:[...s.opponents]}:{}),...(Number.isInteger(s.mode)&&s.mode>=1&&s.mode<=3?{mode:s.mode}:{})};}
    validSetup(s){return object(s)&&(s.mode===undefined||(Number.isInteger(s.mode)&&s.mode>=0&&s.mode<=3))&&this.gridValid(s)&&this.cars.includes(s.car)&&this.tracks.includes(s.track)&&typeof s.reverse==='boolean'&&(s.opponent===null||this.cars.includes(s.opponent))&&this.environments.includes(s.environment===undefined?'daylight.env':s.environment);}
    key(s){const values=[s.track,s.car,s.reverse,s.opponent];if(s.environment&&s.environment!=='daylight.env')values.push(s.environment);if(s.opponents)values.push(s.opponents);if(s.mode)values.push({mode:s.mode});return JSON.stringify(values);}
    decode(raw){
      if(typeof raw!=='string'||raw.length>MAX_BYTES)throw new Error('Invalid saved profile');
      const data=JSON.parse(raw);if(!object(data)||data.version!==VERSION)throw new Error('Unsupported saved profile');
      const records=new Map();
      if(Array.isArray(data.records))for(const r of data.records.slice(0,MAX_RECORDS)){
        if(!this.validSetup(r)||!framesValid(r.frames)||r.data!==this.sha||r.ruleset!==this.ruleset(r))continue;
        const record={track:r.track,car:r.car,reverse:r.reverse,opponent:r.opponent,...this.gridFields(r),frames:r.frames,data:this.sha,ruleset:this.ruleset(r),
          ...(r.environment&&r.environment!=='daylight.env'?{environment:r.environment}:{}),updated:typeof r.updated==='string'&&r.updated.length<=40?r.updated:''};
        const key=this.key(record),previous=records.get(key);if(!previous||r.frames<previous.frames)records.set(key,record);
      }
      return {settings:this.normalize(data.settings),records};
    }
    reload(){
      this.settings=this.defaults();this.records=new Map();this.readOnly=false;this.status='ready';
      try{
        const raw=this.storage().getItem(KEY);if(raw===null)return;
        try{const data=this.decode(raw);this.settings=data.settings;this.records=data.records;this.status='saved';}
        catch{this.readOnly=true;this.status='incompatible';}
      }catch{this.status='unavailable';}
    }
    flush(){
      if(this.readOnly){this.status='incompatible';return false;}
      try{
        const storage=this.storage(),raw=storage.getItem(KEY);
        // Merge improvements made by another tab; do not overwrite unknown schemas.
        if(raw!==null){
          let existing;try{existing=this.decode(raw);}catch{this.readOnly=true;this.status='incompatible';return false;}
          for(const [key,r] of existing.records){const own=this.records.get(key);if(!own||r.frames<own.frames)this.records.set(key,r);}
        }
        const records=[...this.records.values()].slice(0,MAX_RECORDS);
        const encoded=JSON.stringify({version:VERSION,settings:this.settings,records});
        if(encoded.length>MAX_BYTES)throw new Error('Profile too large');
        storage.setItem(KEY,encoded);this.status='saved';return true;
      }catch{this.status='unavailable';return false;}
    }
    setSettings(value){this.settings=this.normalize(value);return this.flush();}
    best(setup){const r=this.validSetup(setup)?this.records.get(this.key(setup)):null;return r?{...r,...this.gridFields(r)}:null;}
    recordLap(setup,frames,{ai=false,disqualified=false}={}){
      if(!this.validSetup(setup)||setup.demo===true||ai||disqualified||!framesValid(frames))return false;
      const previous=this.best(setup);if(previous&&previous.frames<=frames)return false;
      this.records.set(this.key(setup),{track:setup.track,car:setup.car,reverse:setup.reverse,opponent:setup.opponent,...this.gridFields(setup),
        frames,data:this.sha,ruleset:this.ruleset(setup),...(setup.environment&&setup.environment!=='daylight.env'?{environment:setup.environment}:{}),updated:this.now()});
      this.flush();return true; // In-memory improvements survive storage failures.
    }
    clear(){
      this.settings=this.defaults();this.records=new Map();this.readOnly=false;
      try{this.storage().removeItem(KEY);this.status='cleared';return true;}
      catch{this.status='clear-failed';return false;}
    }
  }
  return {Profile,KEY,VERSION,RULESET,FPS,formatFrames};
});
