"use strict";

// Read original runtime assets from the bounded native redplug namespace.
// This is a renderer/platform bridge, not an alternative gameplay implementation.
(function (root) {
  'use strict';

  const mac = new TextDecoder('macintosh');
  function need(b, m) {
    if (!b) throw new Error(m);
  }
  function text(v = '') {
    v = v.trim();
    if (v[0] === '"') {
      const end = v.indexOf('"', 1);
      need(end >= 1, 'Unterminated asset string');
      return v.slice(1, end);
    }
    return v;
  }
  function number(v) {
    const n = Number(v);
    need(Number.isFinite(n), 'Non-finite package geometry');
    return n;
  }
  function vec(v = '{0,0,0}') {
    const a = v.replace(/[{}]/g, '').split(',').map(number);
    need(a.length === 3, 'Invalid vector');
    return a;
  }
  function fields() {
    return new Proxy(Object.create(null), {
      get: (t, k) => t[typeof k === 'string' ? k.toLowerCase() : k],
      set: (t, k, v) => (t[k.toLowerCase()] = v, true)
    });
  }
  function definition(data) {
    const f = fields(),
      records = Object.create(null);
    let current = fields();
    for (let line of mac.decode(data).split(/\r\n|\r|\n/)) {
      let quote = false,
        end = line.length;
      for (let i = 0; i < line.length; i++) {
        if (line[i] === '"') quote = !quote;
        if (line[i] === ';' && !quote) {
          end = i;
          break;
        }
      }
      line = line.slice(0, end).trim();
      if (!line) continue;
      if (line[0] === '#') {
        const i = Number(line.slice(1).trim());
        need(Number.isInteger(i) && i >= 0 && i < 65536, 'Invalid definition record');
        current = records[i] ||= fields();
        continue;
      }
      const m = /^(\S+)\s+(.+)$/.exec(line);
      if (m) (m[1].includes('.') ? current : f)[m[1]] = m[2].trim();
    }
    return [f, records];
  }
  function unit(a) {
    const n = Math.hypot(...a);
    return n ? a.map(v => v / n) : [0, 1, 0];
  }
  function normal(a, b, c) {
    const u = b.map((v, i) => v - a[i]),
      v = c.map((v, i) => v - a[i]);
    return unit([u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]);
  }
  async function database(fn, transform) {
    return new Promise((resolve, reject) => {
      const req = indexedDB.open('redline.packages.v1', 1);
      req.onupgradeneeded = () => req.result.createObjectStore('files');
      req.onerror = () => reject(req.error);
      req.onsuccess = () => {
        const db = req.result;
        try {
          const tx = db.transaction('files', 'readwrite');
          const op = fn(tx.objectStore('files'));
          let result,failure;
          op.onsuccess = () => {
            try{result=transform?transform(op.result,tx.objectStore("files")):op.result;}catch(e){failure=e;tx.abort();}
          };
          tx.oncomplete = () => {
            db.close();
            resolve(result);
          };
          tx.onabort = tx.onerror = () => {
            db.close();
            reject(failure||tx.error || new Error('Package storage transaction failed'));
          };
        } catch (e) {
          db.close();
          reject(e);
        }
      };
    });
  }
  async function stored() {
    try {
      return (await database(s => s.get('plugins'))) || [];
    } catch {
      return [];
    }
  }
  function pluginBounds(files){
    need(Array.isArray(files)&&files.length<=16,'At most 16 plug-ins per session');let total=0;
    for(const f of files){need(f instanceof Blob&&typeof f.name==='string'&&/\.redplug$/i.test(f.name),'Choose .redplug plug-in files');total+=f.size;need(f.size>=24&&f.size<=128*1048576&&total<=256*1048576,'Plug-ins limited to 128 MiB each / 256 MiB total. Use Browser tools → Base archive cache for the original data.redplug.');}
  }
  async function validate(files){
    files=Array.from(files);pluginBounds(files);const batch=new Set();
    for(const f of files){
      const key=f.name.toLowerCase();need(!batch.has(key),'Duplicate plug-in name in selection: '+f.name);batch.add(key);
      const header=new Uint8Array(await f.slice(0,24).arrayBuffer());need(mac.decode(header.slice(0,8))==='R3Dl1n3\0','Not a redplug: '+f.name);
      const slots=new DataView(header.buffer).getUint32(8),end=24+slots*268;need(slots>0&&slots<=32768&&end<=f.size,'Invalid/truncated redplug directory: '+f.name);
      const bytes=new Uint8Array(await f.slice(24,end).arrayBuffer());need(bytes.length===end-24,'Truncated redplug directory: '+f.name);const view=new DataView(bytes.buffer),names=new Set(),ranges=[];
      for(let i=0;i<slots;i++){
        const p=i*268,offset=view.getUint32(p),size=view.getUint32(p+4),packed=view.getUint32(p+8),raw=bytes.subarray(p+12,p+268);
        if(!offset&&!size&&!packed&&raw.every(b=>b===0))continue;
        const zero=raw.indexOf(0);need(zero>0&&zero<32,'Invalid redplug asset name: '+f.name);const name=mac.decode(raw.subarray(0,zero));
        need(name!=='.'&&name!=='..'&&!/[\\/]/.test(name),'Unsafe redplug asset name: '+f.name);const folded=name.replace(/[A-Z]/g,c=>c.toLowerCase());need(!names.has(folded),'Duplicate redplug asset name: '+name);names.add(folded);
        need(size<=128*1048576&&packed>=4&&offset>=end&&offset<=f.size&&packed<=f.size-offset,'Invalid redplug payload range: '+f.name);ranges.push([offset,offset+packed]);
      }
      need(ranges.length>0,'Empty redplug: '+f.name);ranges.sort((a,b)=>a[0]-b[0]);for(let i=1;i<ranges.length;i++)need(ranges[i-1][1]<=ranges[i][0],'Overlapping redplug payloads: '+f.name);
    }
    return files;
  }
  async function commitPlugins(files,replace){
    files=await validate(files);if(!replace)need(files.length,'Drop one or more .redplug files');
    return database(s=>s.get('plugins'),(current,store)=>{
      const previous=current===undefined?[]:current;pluginBounds(previous);
      const next=replace?files:previous.slice();
      if(!replace)for(const file of files){const i=next.findIndex(old=>old.name.toLowerCase()===file.name.toLowerCase());if(i<0)next.push(file);else next[i]=file;}
      pluginBounds(next);const token=crypto.randomUUID();store.put(next,'plugins');store.put(token,'plugins-revision28');return {previous,next,token};
    });
  }
  async function save(files){await commitPlugins(files,true);}
  async function install(files){return (await commitPlugins(files,false)).next.map(f=>f.name);}
  // Persist atomically, then activate at the host's safe native scheduler boundary.
  // On activation failure restore storage only if no newer writer has committed.
  async function activate(files,replace,apply){
    const receipt=await commitPlugins(files,replace);
    try{await apply(receipt.next);}catch(error){
      try{
        const restored=await database(s=>s.get('plugins-revision28'),(token,store)=>{
          if(token!==receipt.token)return false;
          store.put(receipt.previous,'plugins');store.put(crypto.randomUUID(),'plugins-revision28');return true;
        });
        if(!restored)throw new Error('A newer plug-in install was preserved; retry the import to synchronize this game.');
      }catch(recovery){throw new Error(error.message+' (storage recovery: '+recovery.message+')');}
      throw error;
    }
  }
  function baseKey(sha) {
    need(/^[a-f0-9]{64}$/.test(sha), 'Invalid base package identity');
    return 'base:' + sha;
  }
  async function loadBase(sha, fetchBytes, profile) {
    const key = baseKey(sha);
    let cached, mayWrite = true;
    try {
      cached = await profile.async('IndexedDB base archive lookup', () => database(s => s.get(key)));
      if (cached && cached.version === 1 && cached.sha === sha && cached.blob instanceof Blob && cached.blob.size >= 24 && cached.blob.size <= 512 * 1048576) {
        profile.archive = {source: 'IndexedDB', bytes: cached.blob.size, cache: 'hit'};
        return await profile.async('base archive Blob read', () => cached.blob.arrayBuffer(), cached.blob.size);
      }
      if (cached) {mayWrite = false; profile.archive = {source: 'HTTP', cache: 'unknown/invalid cache left intact'};}
    } catch (e) {
      mayWrite = false; profile.archive = {source: 'HTTP', cache: 'unavailable: ' + e.message};
    }
    profile.archive ||= {source: 'HTTP', cache: 'miss'};
    const data = await fetchBytes();
    profile.archive.bytes = data.byteLength;
    if (mayWrite) {
      try {
        await profile.async('IndexedDB base archive write', () => database(s => s.put({version: 1, sha, blob: new Blob([data])}, key)), data.byteLength);
        profile.archive.cache = 'stored';
      } catch (e) {profile.archive.cache = 'write unavailable: ' + e.message;}
    }
    return data;
  }
  async function importBase(file, sha, profile) {
    const key = baseKey(sha);
    need(file && file.size >= 24 && file.size <= 512 * 1048576, 'Select the original data.redplug file (limit 512 MiB)');
    need(globalThis.crypto?.subtle, 'Base verification requires HTTPS or localhost');
    const data = await profile.async('local base File read', () => file.arrayBuffer(), file.size);
    const digest = await profile.async('local base SHA-256 verification', async () => Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', data)), b => b.toString(16).padStart(2, '0')).join(''));
    need(digest === sha, 'This is not the expected base data.redplug. Use the plug-in selector for third-party packages.');
    await profile.async('IndexedDB local base archive write', () => database(s => s.put({version: 1, sha, blob: file}, key)), file.size);
  }
  async function clearBase(sha) { await database(s => s.delete(baseKey(sha))); }
  class PackageScene {
    constructor(runtime, base, profile) {
      this.r = runtime;
      this.base = base;
      this.profile = profile;
      this.names = new Map();
      this.defs = new Map();
      this.models = new Map();
      this.textureNames = new Map();
      this.warnings = [];
      this.expandedBytes = 0;
      this.instances = 0;
      for (let i = 0; i < runtime._rl_asset_count(); i++) {
        const p = runtime._rl_asset_name(i);
        let end = p;
        while (runtime.HEAPU8[end]) end++;
        this.names.set(mac.decode(runtime.HEAPU8.subarray(p, end)).replace(/[A-Z]/g, c => c.toLowerCase()), i);
      }
      this.scene = {
        ...base,
        cars: [],
        tracks: [],
        meshes: {},
        textures: [],
        ui: {},
        effects: {},
        audio: {},
        warnings: this.warnings
      };
    }
    resolve(name) {
      for (const candidate of [name + '.txr', name + '.ima', name]) {
        const k = candidate.replace(/[A-Z]/g, c => c.toLowerCase());
        if (this.names.has(k)) return k;
      }
      throw new Error('Missing package dependency: ' + name);
    }
    ref(name) {
      return this.names.get(this.resolve(name));
    }
    nameAt(p) {
      let end = p;
      while (this.r.HEAPU8[end]) end++;
      return mac.decode(this.r.HEAPU8.subarray(p, end));
    }
    get(name) {
      const ref = this.ref(name),
        r = this.r;
      return this.profile.sync('package decode/read', () => {
        const p = r._rl_asset_data(ref);
        need(p, r.UTF8ToString(r._rl_runtime_error()));
        const n = r._rl_asset_size(ref);
        need(n >= 0 && n <= 128 * 1048576, 'Invalid decoded asset size');
        const copy = new Uint8Array(r.HEAPU8.subarray(p, p + n));
        r._rl_asset_release(ref);
        return copy;
      });
    }
    def(name) {
      const key = this.resolve(name);
      if (!this.defs.has(key)) this.defs.set(key, this.profile.sync('definition bridge parsing', () => definition(this.get(key))));
      return this.defs.get(key);
    }
    texture(name, variant = 0) {
      let key;try{key=this.resolve(name||'null.raw');}catch(error){if(!name||name==='null.raw')throw error;const warning='Missing texture '+name+'; using original null.raw fallback';if(!this.warnings.includes(warning)){this.warnings.push(warning);console.warn(warning);}key=this.resolve('null.raw');}
      if (variant) {
        const dot = key.indexOf('.'),
          alt = key.slice(0, dot) + '#' + variant.toString(16) + key.slice(dot);
        try {
          key = this.resolve(alt);
        } catch {}
      }
      if (this.textureNames.has(key)) return this.textureNames.get(key);
      if (key.endsWith('.url')) {
        const [f] = this.def(key);
        return this.texture(text(f.offlineImage));
      }
      const id = this.scene.textures.length,
        ref = this.names.get(key);
      let item = {
        id,
        name: key,
        ref
      };
      if (key.endsWith('.txr')) {
        const bytes = this.get(key),
          v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        need(bytes.length >= 8, 'Truncated cached texture');
        const offset = v.getUint32(4);
        need(offset <= bytes.length - 36, 'Invalid texture level');
        item = {
          ...item,
          width: v.getUint32(offset + 16),
          height: v.getUint32(offset + 20),
          cached: true
        };
      } else {
        const original = this.base.textures.find(t => t.name.toLowerCase() === key);
        if (original && this.r._rl_asset_origin(ref) === 0) item = {
          ...original,
          id,
          ref,
          fallback: true
        };else if(key.endsWith('.png')){
          const bytes=this.get(key);let size;try{size=root.RedlinePNG.inspect(bytes);}catch(error){throw new Error('PNG '+key+': '+error.message);}item={...item,...size,png:true,encoded:bytes.buffer};
        }else if(/\.jpe?g$/.test(key)){
          const bytes=this.get(key);let size;try{size=root.RedlineJPEG.inspect(bytes);}catch(error){throw new Error('JPEG '+key+': '+error.message);}item={...item,...size,jpeg:true,encoded:bytes.buffer};
        }else if(key.endsWith('.raw3d')) {
          const bytes=this.get(key),size=Math.sqrt(bytes.length/8);need(Number.isInteger(size)&&size<=4096,'Invalid original 2-layer raw3d');item={...item,width:size,height:size,raw3d:true};
        }else if (key.endsWith('.raw')) {
          const bytes = this.get(key),
            size = Math.sqrt(bytes.length / 3);
          need(Number.isInteger(size) && size <= 4096, 'Invalid raw texture');
          item = {
            ...item,
            width: size,
            height: size,
            raw: true
          };
        } else throw new Error('Unsupported package image ' + key + ' (supported: non-interlaced 8-bit PNG, 8-bit JPEG, cached .txr or RGB .raw textures)');
      }
      this.scene.textures.push(item);
      this.textureNames.set(key, id);
      return id;
    }
    model(name) {
      const key = this.resolve(name);
      if (this.models.has(key)) return this.models.get(key);
      return this.profile.sync('model parsing/vertex expansion', () => {
        const bytes = this.get(key),
          v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        need(bytes.length >= 28, 'Truncated model');
        const nv = v.getUint32(0),
          nn = v.getUint32(4),
          nt = v.getUint32(8),
          nf = v.getUint32(12),
          nm = v.getUint32(16),
          flags = v.getUint32(20),
          fs = flags & 2 ? 64 : 52;
        need(Number.isFinite(v.getFloat32(24)) && v.getFloat32(24) >= 0 && (!(flags & 2) || nm % 2 === 0) && nv <= 1000000 && nn <= 1000000 && nt <= 1000000 && nf <= 100000 && nm <= 4096 && 28 + nv * 12 + nn * 12 + nt * 8 + nf * fs + nm * 80 <= bytes.length, 'Invalid/oversized model');
        let p = 28;
        const vectors = (n, width) => {
          const a = [];
          for (let i = 0; i < n; i++) {
            const row = [];
            for (let j = 0; j < width; j++, p += 4) row.push(number(v.getFloat32(p)));
            a.push(row);
          }
          return a;
        };
        const points = vectors(nv, 3),
          normals = vectors(nn, 3),
          texels = vectors(nt, 2),
          faces = [];
        for (let i = 0; i < nf; i++, p += fs) {
          const raw = v.getInt32(p),
            material = raw === -1 ? 0 : raw & 0x7fffffff;
          need(material <= (flags & 2 ? nm / 2 : nm), 'Invalid model material');
          const corners = [];
          for (let j = 0; j < 3; j++) {
            const c = p + 4 + j * (flags & 2 ? 20 : 16),
              vi = v.getInt32(c),
              ni = v.getInt32(c + 4),
              ti = v.getInt32(c + 8),
              t2 = flags & 2 ? v.getInt32(c + 12) : -1;
            need(vi >= 1 && vi <= nv && (ni === -1 || ni >= 1 && ni <= nn) && (ti === -1 || ti >= 1 && ti <= nt) && (t2 === -1 || t2 >= 1 && t2 <= nt), 'Invalid model index');
            corners.push([vi, ni, ti, t2]);
          }
          faces.push({
            material,
            corners,
            force: raw < 0
          });
        }
        const materials = [];
        for (let i = 0; i < nm; i++, p += 80) {
          const nameBytes = bytes.subarray(p, p + 32),
            end = nameBytes.indexOf(0);
          need(end >= 0, 'Unterminated material');
          materials.push({
            texture: mac.decode(nameBytes.subarray(0, end)),
            flags: v.getUint32(p + 36)
          });
        }
        const vertices = [],
          groups = [];
        for (let material = 1; material <= (flags & 2 ? nm / 2 : nm); material++) for (const force of [false, true]) {
          const start = vertices.length / 10;
          for (const face of faces) if (face.material === material && face.force === force) {
            const n = normal(...face.corners.map(c => points[c[0] - 1]));
            for (const [vi, ni, ti, t2] of face.corners) vertices.push(...points[vi - 1], ...(ni === -1 ? n : normals[ni - 1]), ...(ti === -1 ? [0, 0] : texels[ti - 1]), ...(t2 === -1 ? [0, 0] : texels[t2 - 1]));
          }
          if (vertices.length / 10 > start) groups.push({
            start,
            count: vertices.length / 10 - start,
            material,
            flags: force ? materials[material - 1].flags & ~2 : materials[material - 1].flags
          });
        }
        const out = {
          data: new Float32Array(vertices).buffer,
          groups,
          materials,
          multi: !!(flags & 2)
        };
        need(this.expandedBytes + out.data.byteLength <= 128 * 1048576, 'Expanded package model budget exceeded');
        this.expandedBytes += out.data.byteLength;
        this.models.set(key, out);
        return out;
      });
    }
    mesh(name, variant = 0) {
      const key = this.resolve(name) + ':' + variant;
      if (this.scene.meshes[key]) return key;
      const model = this.model(name),
        groups = model.groups.map(g => ({
          ...g,
          texture: this.texture(model.materials[g.material - 1].texture, variant),
          light: model.multi ? this.texture(model.materials[g.material - 1 + model.materials.length / 2].texture) : -1,
          lightSource: model.multi ? model.materials[g.material - 1 + model.materials.length / 2].texture : null,
          lightFlags: model.multi ? model.materials[g.material - 1 + model.materials.length / 2].flags : 0
        }));
      this.scene.meshes[key] = {
        data: model.data,
        groups,
        name
      };
      return key;
    }
    instance(name, pos = [0, 0, 0], rotation = [0, 0, 0], scale = [1, 1, 1], variant = 0) {
      need(++this.instances <= 131072, 'Package scene instance budget exceeded');
      return {
        mesh: this.mesh(name, variant),
        pos,
        rotation,
        scale
      };
    }
    car(name, color = 0) {
      const [f, records] = this.def(name), wheels = Number(f.numWheels);
      need(Number.isInteger(wheels) && wheels >= 4 && wheels <= 6, 'Unsupported wheel count: ' + name);
      const objects = [this.instance(text(f.model), undefined, undefined, undefined, color)];
      if (text(f.interiorModel)) objects.push(this.instance(text(f.interiorModel), undefined, undefined, undefined, color));
      const addons = Number(f.initialAddOns || 0), count = Number(f.numAddOns || 0);
      need(Number.isInteger(count) && count >= 0 && count <= 32, 'Invalid add-on count');
      for(let i=0;i<count;i++) if(((addons >>> i)&1) && Number(records[i]?.['addOns.hasGraphic'] || 0))
        objects.push({...this.instance(text(records[i]['addOns.model']), undefined, undefined, undefined, color)});
      for (let i = 0; i < wheels; i++) {
        const w = records[i], pos = vec(w['wheels.pos']), radius = number(w['wheels.radius']);
        objects.push({...this.instance(text(w['wheels.model']), pos, [0, pos[0]>0?180:0,0], [number(w['wheels.width']),radius,radius], Number(w['wheels.texture']||0)), part:i});
      }
      const steeringRadius=Number(f.steeringWheelRadius||0);
      if(steeringRadius){
        const key='steering-wheel:'+this.resolve(name),data=[];
        for(const [x,y,u,v] of [[-1,-1,0,1],[-1,1,0,0],[1,-1,1,1],[-1,1,0,0],[1,-1,1,1],[1,1,1,0]])data.push(x,y,0,0,0,1,u,v,0,0);
        this.scene.meshes[key]={data:new Float32Array(data).buffer,name:'original steering wheel',groups:[{start:0,count:6,texture:this.texture(text(f.steeringWheelTexture)),light:-1,flags:1|2|64}]};
        objects.push({mesh:key,pos:vec(f.steeringWheelPos),rotation:[Number(f.steeringWheelAngle||0),0,0],scale:[steeringRadius,steeringRadius,steeringRadius],part:-4});
      }
      if(Number(f.noDriverModel||0)===0)objects.push({...this.instance('driver.mdl',vec(f.driverPos)),part:-2,raceOnly:true});
      return objects;
    }
    prepareCar(index, color = 0) {
      const car = this.scene.cars[index];need(car && Number.isInteger(color) && color >= 0 && color < car.variants.length, 'Invalid car/paint');
      if(!car.variants[color]) car.variants[color] = this.car(car.source,color);
      if(color===0)car.objects=car.variants[0];return car.variants[color];
    }
    prepareTrack(index) {
      const track=this.scene.tracks[index];need(track,'Invalid map');
      if(!track.objects)Object.assign(track,this.track(track.source));return track.objects;
    }
    prepareEnvironment(trackIndex, environmentIndex) {
      const track=this.scene.tracks[trackIndex], requested=this.scene.environments[environmentIndex];need(track&&requested,'Invalid weather');
      const [m,records]=this.def(track.source);let [f]=this.def(requested.source),actual=requested.source;
      if(Number(m.useAltEnv||0)&&Number(f.hasAltEnv||0)){actual=text(f.altEnv);[f]=this.def(actual);}
      let override={};for(let i=0;i<Number(m.numMapEnvs||0);i++)if(Number(records[i]?.['mapEnv.envFlags']||0)&Number(f.envFlags||0))override=records[i];
      const sky=['sky0','sky90','sky180','sky270','skytop','skybot'].map(k=>this.texture(text(override['mapEnv.'+k])||text(f[k])));
      const effects={};for(const name of [text(f.particlesType),'raindrop-screen.pct','Particle.pct','lightreflection.pct'])if(name)effects[name]=this.texture(name);
      // UseMaterial2 selects the SECOND material by effective environment flags,
      // independently of the first material's car/object paint variant.
      const flags=Number(f.envFlags||0), lightmaps=[], seen=new Set();
      const objects=[...(track.objects||[]),...this.scene.cars.flatMap(c=>c.variants.filter(Boolean).flat())];
      for(const object of objects)for(const group of this.scene.meshes[object.mesh].groups){
        if(!group.lightSource)continue;
        const base=this.ref(group.lightSource);if(seen.has(base))continue;seen.add(base);
        const texture=this.texture(group.lightSource,flags);
        lightmaps.push({base,texture,ref:this.scene.textures[texture].ref});
      }
      return {source:actual,name:text(f.name),flags,sky,effects,lightmaps};
    }
    track(name) {
      const [f, records] = this.def(name);

      const count = Number(f.numObjs);
      need(Number.isInteger(count) && count >= 0 && count <= 65536, 'Invalid map object count');
      const objects = [];
      for (let i = 0; i < count; i++) {
        const o = records[i];
        if (!o?.['obj.model']) continue;
        let model = text(o['obj.model']);
        if (model.toLowerCase().endsWith('.ent')) model = text(this.def(model)[0].model);
        objects.push({
          ...this.instance(model, vec(o['obj.pos']), vec(o['obj.dir']), undefined, Number(o['obj.color'] || 0)),
          mapObject: i,
          envFlags: Number(o['obj.envFlags'] || 0)
        });
      }
      const bytes = this.get(text(f.road)),
        v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength),
        n = v.getUint32(0);
      need(n >= 2 && n <= 65536 && 4 + 44 * n <= bytes.length, 'Invalid map road');
      const path = [];
      for (let i = 0; i < n; i++) path.push([number(v.getFloat32(4 + 44 * i)), number(v.getFloat32(8 + 44 * i)), number(v.getFloat32(12 + 44 * i))]);
      const center = [0, 1, 2].map(j => {
        let lo = Infinity,
          hi = -Infinity;
        for (const p of path) {
          lo = Math.min(lo, p[j]);
          hi = Math.max(hi, p[j]);
        }
        return (lo + hi) / 2;
      });
      return {
        name: text(f.name),
        source: name,
        objects,
        center,
        distance: 900,
        probe: 90.5,
        mapPath: path.map(p => [p[0], p[2]])
      };
    }
    build() {
      const cars = ['500gt.car','mini.car','diablo.car'], maps=['city2.mapinfo','highspeed.mapinfo'];
      for(const [name] of this.names){if(name.endsWith('.car')&&!cars.includes(name))cars.push(name);if(name.endsWith('.mapinfo')&&!maps.includes(name))maps.push(name);}
      need(cars.length<=64&&maps.length<=128,'Package catalog limit exceeded');
      this.scene.cars=cars.map(name=>{const [f]=this.def(name),n=Math.max(1,Number(f.numColors||1)),wheels=Number(f.numWheels);need(Number.isInteger(n)&&n<=256&&wheels>=4&&wheels<=6,'Invalid car shape');return {name:text(f.carName),source:name,numWheels:wheels,magic:!!Number(f.magic||0),secret:!!Number(f.secret||0),objects:null,variants:Array(n).fill(null),audio:Object.fromEntries(['engineSample','hallSample'].map(k=>[k,this.resolve(text(f[k]))]))};});
      this.scene.tracks=maps.map(name=>{const [f]=this.def(name);return {name:text(f.name),source:name,loop:!!Number(f.loop||0),hidden:!!Number(f.hideMap||0),objects:null,center:[0,0,0],distance:900,probe:90.5};});
      const environments=['daylight.env'];for(const [name] of this.names)if(name.endsWith('.env')&&!environments.includes(name))environments.push(name);
      this.scene.environments=environments.map(source=>({source,name:text(this.def(source)[0].name)}));
      for (const [name, id] of Object.entries(this.base.ui)) this.scene.ui[name] = this.texture(this.base.textures[id].name);
      for (const [name, id] of Object.entries(this.base.effects)) this.scene.effects[name] = this.texture(this.base.textures[id].name);
      for (const name of maps) {
        const [f] = this.def(name);
        for (const field of ['image', ...(Number(f.hasOverview) ? ['overview'] : [])]) if (text(f[field])) this.scene.ui[text(f[field])] = this.texture(text(f[field]));
      }
      for (const [name] of this.names) if (/\.(wav\.ima|wav|aiff|aif)$/.test(name)) this.scene.audio[name] = {
        ...this.base.audio[name],
        package: true
      };
      this.scene.packageAudio = (name, context) => this.profile.async('audio package decode/PCM preparation', () => packageSound(this.get(name), context));
      this.scene.nativeName = p => this.nameAt(p);
      return this.scene;
    }
  }
  const STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767],
    INDEX = [-1, -1, -1, -1, 2, 4, 6, 8];
  function packageSound(bytes, context) {
    const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength),
      tag = (p, n) => String.fromCharCode(...bytes.subarray(p, p + n));
    need(bytes.length >= 16, 'Truncated sound');
    if (tag(0, 4) === 'asnd') {
      const frames = v.getUint32(4),
        rate = v.getUint32(8) / 65536;
      need(tag(12, 4) === 'mIMA' && frames > 0 && frames <= 10000000 && Number.isInteger(rate) && rate >= 8000 && rate <= 96000 && bytes.length === 16 + Math.ceil(frames / 2), 'Unsupported/invalid asnd audio');
      const buffer = context.createBuffer(1, frames, rate),
        out = buffer.getChannelData(0);
      let prediction = 0,
        index = 0;
      for (let i = 0; i < frames; i++) {
        const byte = bytes[16 + (i >> 1)],
          n = i & 1 ? byte & 15 : byte >> 4,
          s = STEP[index],
          delta = (s >> 3) + (n & 4 ? s : 0) + (n & 2 ? s >> 1 : 0) + (n & 1 ? s >> 2 : 0);
        prediction = Math.max(-32768, Math.min(32767, prediction + (n & 8 ? -delta : delta)));
        index = Math.max(0, Math.min(88, index + INDEX[n & 7]));
        out[i] = prediction / 32768;
      }
      return buffer;
    }
    if (tag(0, 4) === 'FORM' && tag(8, 4) === 'AIFF') {
      const end = 8 + v.getUint32(4);
      need(end <= bytes.length, 'Truncated AIFF');
      const chunks = {};
      for (let p = 12; p + 8 <= end;) {
        const name = tag(p, 4),
          n = v.getUint32(p + 4);
        p += 8;
        need(p + n <= end, 'Truncated AIFF chunk');
        chunks[name] = [p, n];
        p += n + (n & 1);
      }
      const c = chunks.COMM,
        s = chunks.SSND;
      need(c && c[1] >= 18 && s && s[1] >= 8, 'Missing AIFF chunks');
      const channels = v.getUint16(c[0]),
        frames = v.getUint32(c[0] + 2),
        bits = v.getUint16(c[0] + 6),
        exp = v.getUint16(c[0] + 8),
        mantissa = v.getUint32(c[0] + 10) * 4294967296 + v.getUint32(c[0] + 14),
        rate = mantissa / Math.pow(2, 63) * Math.pow(2, exp - 16383),
        start = s[0] + 8 + v.getUint32(s[0]);
      need((channels === 1 || channels === 2) && bits === 16 && frames > 0 && frames <= 10000000 && Number.isInteger(rate) && rate >= 8000 && rate <= 96000 && start + frames * channels * 2 <= s[0] + s[1], 'Unsupported AIFF PCM');
      const buffer = context.createBuffer(channels, frames, rate);
      for (let c = 0; c < channels; c++) {
        const out = buffer.getChannelData(c);
        for (let i = 0; i < frames; i++) out[i] = v.getInt16(start + (i * channels + c) * 2) / 32768;
      }
      return buffer;
    }
    if (tag(0, 4) === 'RIFF' && tag(8, 4) === 'WAVE') return context.decodeAudioData(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength));
    throw new Error('Unsupported plug-in audio format');
  }
  async function ghostOp(fn, transform) {
    return new Promise((resolve, reject) => {
      const req = indexedDB.open('redline.ghosts.v1', 1);
      req.onupgradeneeded = () => req.result.createObjectStore('clips', {keyPath: 'key'});
      req.onerror = () => reject(req.error);
      req.onsuccess = () => {
        const db = req.result;
        try {
          const tx = db.transaction('clips', 'readwrite'), store = tx.objectStore('clips'), op = fn(store);
          let value;
          op.onsuccess = () => {
            try { value = transform ? transform(store, op.result) : op.result; }
            catch (e) { tx.abort(); reject(e); }
          };
          tx.oncomplete = () => { db.close(); resolve(value); };
          tx.onabort = tx.onerror = () => { db.close(); reject(tx.error || new Error('Ghost storage failed')); };
        } catch (e) { db.close(); reject(e); }
      };
    });
  }
  async function loadGhost(key) {
    const row = await ghostOp(s => s.get(key));
    if (!row) return null;
    need(row.version === 1 && row.blob instanceof Blob && row.blob.size > 0 && row.blob.size <= 20 * 1048576, 'Unknown/corrupt saved ghost left untouched');
    return row.blob.arrayBuffer();
  }
  async function clearGhosts(prefix) {
    await ghostOp(s => s.getAllKeys(), (store, keys) => { for (const key of keys) if (key.startsWith(prefix + ':')) store.delete(key); });
  }
  async function saveGhost(key, bytes) {
    need(key.length <= 2048 && bytes.byteLength >= 1492 && bytes.byteLength <= 20 * 1048576, 'Ghost storage limit exceeded');
    const frames = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(1488);
    need(frames > 0 && frames <= 75 * 86400, 'Invalid ghost duration');
    // Compare, evict and replace in ONE serialized transaction, including tabs.
    await ghostOp(s => s.getAll(), (store, all) => {
      const old = all.find(r => r.key === key);
      if (old) {
        need(old.version === 1 && old.blob instanceof Blob && old.frames > 0, 'Unknown/corrupt saved ghost left untouched');
        if (old.frames <= frames) return;
      }
      const rows = all.filter(r => r.key !== key).sort((a, b) => a.updated - b.updated);
      let total = rows.reduce((n, r) => n + (r.blob?.size || 0), 0) + bytes.byteLength;
      while (rows.length >= 64 || total > 64 * 1048576) {
        const row = rows.shift(); need(row, 'Ghost cache full');
        total -= row.blob?.size || 0; store.delete(row.key);
      }
      store.put({key, version: 1, updated: Date.now(), frames, blob: new Blob([bytes])});
    });
  }
  root.RedlinePackages = {
    loadGhost,saveGhost,clearGhosts,
    PackageScene,
    loadBase,
    importBase,
    clearBase,
    stored,
    save,
    install,validate,activate,
    definition,
    packageSound
  };
})(globalThis);
