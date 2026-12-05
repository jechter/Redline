// Original sample playback via Web Audio, not the proprietary Sound Tool API.
(function(root){
'use strict';
class RedlineAudio {
  constructor(scene,runtime){this.scene=scene;this.runtime=runtime;this.enabled=false;this.volume=.45;this.buffers=new Map();this.failed=new Set();this.loops=new Map();this.shots=new Set();this.epoch=0;this.cars=[];this.status='Sound off · click to enable';this.echo=[0,0];this.lastEvent=[0,0];}
  async enable(){
    try{
      if(!this.context){const Context=globalThis.AudioContext||globalThis.webkitAudioContext;if(!Context)throw new Error('Web Audio unavailable');this.context=new Context();this.master=this.context.createGain();const limit=this.context.createDynamicsCompressor();limit.threshold.value=-12;limit.ratio.value=6;this.master.connect(limit);limit.connect(this.context.destination);}
      this.enabled=true;for(const name of this.failed)this.buffers.delete(name);this.failed.clear();await this.context.resume();this.master.gain.setTargetAtTime(this.volume,this.context.currentTime,.02);this.status=this.context.state==='running'?'Sound on':'Click sound again to resume';
    }catch{this.enabled=false;this.status='Audio unavailable · game remains playable';}
  }
  mute(){this.enabled=false;this.stop();this.status='Sound off · click to enable';}
  toggle(){if(!this.enabled||this.context?.state!=='running')return this.enable();this.mute();return Promise.resolve();}
  setVolume(value){this.volume=Math.max(0,Math.min(1,value));if(this.master)this.master.gain.setTargetAtTime(this.volume,this.context.currentTime,.02);}
  stop(){this.epoch++;for(const node of [...this.loops.values(),...this.shots]){try{node.source?.stop();}catch{}node.gain?.disconnect();node.pan?.disconnect();}this.loops.clear();this.shots.clear();}
  session(cars){this.stop();this.cars=cars;this.echo=Array(cars.length).fill(0);this.lastEvent=Array(cars.length).fill(0);}
  async buffer(name){
    if(this.failed.has(name)||!this.scene.audio[name])return null;
    if(!this.buffers.has(name))this.buffers.set(name,(async()=>{
      try{if(this.scene.audio[name].package)return this.scene.packageAudio(name,this.context);const response=await fetch('assets/'+this.scene.audio[name].file);if(!response.ok)throw new Error('Missing audio');const bytes=await response.arrayBuffer();return await this.context.decodeAudioData(bytes);}
      catch{this.failed.add(name);if(this.enabled)this.status='Sound on · some samples unavailable';return null;}
    })());
    return this.buffers.get(name);
  }
  make(buffer,loop){const c=this.context,source=c.createBufferSource(),gain=c.createGain(),pan=c.createStereoPanner();source.buffer=buffer;source.loop=loop;source.connect(gain);gain.connect(pan);pan.connect(this.master);return {source,gain,pan};}
  loop(key,name,gain,pitch,pan){
    const c=this.context;let node=this.loops.get(key);
    if(node&&node.name!==name){try{node.source?.stop();}catch{}node.gain?.disconnect();node.pan?.disconnect();this.loops.delete(key);node=null;}
    if(!node){node={name,gainValue:gain,pitchValue:pitch,panValue:pan};this.loops.set(key,node);const epoch=this.epoch;
      this.buffer(name).then(buffer=>{if(!buffer||epoch!==this.epoch||!this.enabled||this.loops.get(key)!==node)return;
        Object.assign(node,this.make(buffer,true));node.gain.gain.value=0;node.source.playbackRate.value=Math.max(.12,Math.min(4,node.pitchValue));node.source.start();
      });
    }
    node.gainValue=Math.max(0,Math.min(2,gain));node.pitchValue=Math.max(.12,Math.min(4,pitch));node.panValue=pan;
    if(node.source){node.gain.gain.setTargetAtTime(node.gainValue,c.currentTime,.04);node.source.playbackRate.setTargetAtTime(node.pitchValue,c.currentTime,.04);node.pan.pan.setTargetAtTime(Math.max(-1,Math.min(1,pan)),c.currentTime,.04);}
  }
  endLoop(key){const node=this.loops.get(key);if(!node)return;try{node.source?.stop();}catch{}node.gain?.disconnect();node.pan?.disconnect();this.loops.delete(key);}
  shot(name,gain,actor){
    const epoch=this.epoch,time=this.context.currentTime;if(this.shots.size>=8||time-this.lastEvent[actor]<.12)return;this.lastEvent[actor]=time;
    this.buffer(name).then(buffer=>{if(!buffer||epoch!==this.epoch||!this.enabled||this.shots.size>=8)return;
      const node=this.make(buffer,false);node.gain.gain.value=Math.min(.8,gain*.22);this.shots.add(node);node.source.onended=()=>{node.source.disconnect();node.gain.disconnect();node.pan.disconnect();this.shots.delete(node);};node.source.start();
    });
  }
  updateMenu(){
    const r=this.runtime;for(let i=0;i<r._rl_sound_event_count();i++)if(this.enabled&&this.context?.state==='running')this.shot((this.scene.nativeName||r.UTF8ToString)(r._rl_sound_event_name(i)),r._rl_sound_event_volume(i),0);r._rl_sound_events_clear();
  }
  update(active){
    const r=this.runtime,events=[];for(let i=0;i<r._rl_sound_event_count();i++)events.push([(this.scene.nativeName||r.UTF8ToString)(r._rl_sound_event_name(i)),r._rl_sound_event_volume(i),r._rl_sound_event_actor(i)]);r._rl_sound_events_clear();
    if(!active||!this.enabled||this.context?.state!=='running'){if(this.loops.size||this.shots.size)this.stop();return;}
    for(let actor=0;actor<this.cars.length;actor++){
      const ptr=r._rl_audio_state(actor);if(!ptr)continue;const s=Array.from(r.HEAPF32.subarray(ptr/4,ptr/4+17)),car=this.scene.cars[this.cars[actor]];
      const dx=s[7]-s[11],dy=s[8]-s[12],dz=s[9]-s[13],distance=Math.hypot(dx,dy,dz),pan=(dx*s[14]+dy*s[15]+dz*s[16])/Math.max(1,distance);
      const attenuation=Math.min(1,7/(7+.6*Math.max(0,distance-7)));this.echo[actor]+=Math.max(-1/3,Math.min(1/3,s[6]-this.echo[actor]));
      this.loop(actor+'engine',car.audio.engineSample,s[0]*.45*attenuation*(1-this.echo[actor]),s[1],pan);
      this.loop(actor+'hall',car.audio.hallSample,s[0]*.45*attenuation*this.echo[actor],s[1],pan);
      this.loop(actor+'skid',r.UTF8ToString(r._rl_skid_sound(actor)),s[2]*.25*attenuation,s[3],pan);
      if(r._rl_light_flags(actor)&128)this.loop(actor+'horn',r.UTF8ToString(r._rl_horn_sample(actor)),.7*attenuation,r._rl_horn_pitch(actor),pan);else this.endLoop(actor+'horn');
      if(actor===0)this.loop('wind','wind.wav.ima',s[4]*.10,s[5],0);
    }
    for(const [name,volume,actor] of events)this.shot(name,volume,actor);
  }
}
root.RedlineAudio=RedlineAudio;
})(globalThis);
