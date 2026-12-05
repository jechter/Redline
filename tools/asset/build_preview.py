#!/usr/bin/env python3
"""Build a small, generated visual-preview bundle from the original package.

This converts disk assets, not game logic. The browser does not need the SDKs.
"""
import argparse
import array
import hashlib
import io
import json
import math
from pathlib import Path
import re
import struct
import sys
from formats import model, road, texture_levels
from audio import wav
from images import pict_image
from inspect_package import index_package, decoder


def definition(data):
    fields, records, current = {}, {}, {}
    for line in data.decode('mac_roman').splitlines():
        line = line.split(';', 1)[0].strip()
        if not line:
            continue
        if line.startswith('#'):
            current = records.setdefault(int(line.lstrip('#').strip()), {})
            continue
        parts = line.split(None, 1)
        if len(parts) != 2:
            continue
        key, value = parts
        if '.' in key:
            current[key] = value
        else:
            fields[key] = value
    return fields, records


def text(value):
    return value.strip('"')


def vec(value):
    return [float(x) for x in value.strip('{}').split(',')]


def unit(v):
    n = math.sqrt(sum(x*x for x in v))
    return [x/n for x in v] if n else [0,1,0]


def normal(a,b,c):
    u=[b[i]-a[i] for i in range(3)];v=[c[i]-a[i] for i in range(3)]
    return unit([u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]])


class Bundle:
    def __init__(self, package, library, output):
        self.data = package.read_bytes()
        self.entries = {e['name'].lower():e for e in index_package(self.data)[2]}
        self.decode = decoder(library)
        self.output = output
        output.mkdir(parents=True, exist_ok=True)
        self.textures, self.meshes, self.used, self.warnings = {}, {}, {}, []

    def resolve(self, name):
        for candidate in [name+'.txr', name+'.ima', name]:
            if candidate.lower() in self.entries:
                return self.entries[candidate.lower()]['name']
        raise ValueError(f'missing asset: {name}')

    def get(self, name):
        name = self.resolve(name)
        e=self.entries[name.lower()]
        if e['unpacked'] > 128*1024*1024:
            raise ValueError('asset too large')
        data=self.decode(self.data[e['offset']:e['offset']+e['packed']], e['unpacked'])
        self.used[name]=hashlib.sha256(data).hexdigest()
        return data

    def texture(self, name, variant=0, full_resolution=False):
        from PIL import Image
        name = self.resolve(name or 'null.raw')
        if variant:
            base, sep, ext=name.partition('.')
            alt=f'{base}#{variant:x}{sep}{ext}'
            if alt.lower() in self.entries:
                name=self.resolve(alt)
        existing=self.textures.get(name)
        if existing and (not full_resolution or existing.get('full_resolution')):
            return existing['id']
        data=self.get(name)
        if name.endswith('.url'):
            fields,_=definition(data)
            return self.texture(text(fields['offlineImage']),full_resolution=full_resolution)
        if name.endswith('.txr'):
            levels=texture_levels(data)
            # Keep bootstrap textures at <=512px using existing original mips.
            level=levels[0] if full_resolution else next((x for x in levels if max(x['width'],x['height'])<=512),levels[-1])
            w,h=level['width'],level['height']
            if level['packed']:
                fourcc={0x83f0:b'DXT1',0x83f1:b'DXT1',0x83f2:b'DXT3',0x83f3:b'DXT5'}[level['internal']]
                header=struct.pack('<7I',124,0x81007,h,w,len(level['pixels']),0,1)+bytes(44)
                header+=struct.pack('<II4s5I',32,4,fourcc,0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0)
                image=Image.open(io.BytesIO(b'DDS '+header+level['pixels'])).convert('RGBA')
            else:
                mode={0x1907:'RGB',0x1908:'RGBA',0x1909:'L'}[level['format']]
                image=Image.frombytes(mode,(w,h),level['pixels']).convert('RGBA')
        elif name.endswith('.raw3d'):
            size=math.isqrt(len(data)//8)
            if size*size*8 != len(data): raise ValueError('invalid raw3d')
            # Preview uses first layer; animated/reflection texture mixing is later.
            image=Image.frombytes('RGBA',(size,size),data[:size*size*4])
        elif name.endswith('.raw'):
            size=math.isqrt(len(data)//3)
            if size*size*3 != len(data): raise ValueError('invalid RGB raw')
            image=Image.frombytes('RGB',(size,size),data).convert('RGBA')
        else:
            try:
                image=Image.open(io.BytesIO(data)).convert('RGBA')
            except Exception as exc:
                if name.endswith('.pct'):
                    try:image=pict_image(data)
                    except Exception:
                        if full_resolution:raise
                        self.warnings.append(f'Preview placeholder for legacy image {name}: PICT conversion failed')
                        return self.texture('null.raw')
                elif full_resolution:raise
                else:
                    self.warnings.append(f'Preview placeholder for legacy image {name}: {type(exc).__name__}')
                    return self.texture('null.raw')
        if not full_resolution and max(image.size)>512:
            image.thumbnail((512,512), Image.Resampling.LANCZOS)
        idx=existing['id'] if existing else len(self.textures)
        path=f'texture-{idx}.rgba'
        (self.output/path).write_bytes(image.tobytes())
        self.textures[name]=dict(id=idx,name=name,file=path,width=image.width,height=image.height,full_resolution=full_resolution)
        return idx

    def mesh(self, name, variant=0):
        key=f'{name}:{variant}'
        if key in self.meshes:
            return key
        m=model(self.get(name)); groups=[]; vertices=array.array('f')
        count=len(m['materials'])//(2 if m['multitexture'] else 1)
        for material in range(1,count+1):
            mat=m['materials'][material-1]
            # Sphere-map materials still have a base UV texture; the additional
            # environment reflection pass is deferred, not the base color.
            tex=self.texture(mat['texture'],variant)
            light=-1
            if m['multitexture']:
                second=m['materials'][material-1+count]
                if second['texture']: light=self.texture(second['texture'])
            for forced_opaque in (False, True):
                start=len(vertices)//10
                for face, corners, force in m['faces']:
                    if face != material or force != forced_opaque:continue
                    fallback=normal(*(m['vertices'][c[0]-1] for c in corners))
                    for vi,ni,ti,t2 in corners:
                        p=m['vertices'][vi-1]
                        n=m['normals'][ni-1] if ni!=-1 else fallback
                        uv=m['texels'][ti-1] if ti!=-1 else (0,0)
                        uv2=m['texels'][t2-1] if t2!=-1 else (0,0)
                        vertices.extend((*p,*n,*uv,*uv2))
                if len(vertices)//10>start:
                    flags=mat['flags'] & ~2 if forced_opaque else mat['flags']
                    groups.append(dict(start=start,count=len(vertices)//10-start,texture=tex,light=light,flags=flags))
        if sys.byteorder!='little':vertices.byteswap()
        path=f'mesh-{len(self.meshes)}.bin'
        (self.output/path).write_bytes(vertices.tobytes())
        self.meshes[key]=dict(file=path,groups=groups,name=name)
        return key

    def instance(self,name,pos=(0,0,0),rotation=(0,0,0),scale=(1,1,1),variant=0):
        return dict(mesh=self.mesh(name,variant),pos=pos,rotation=rotation,scale=scale)


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('package',type=Path);ap.add_argument('--decoder',required=True)
    ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();b=Bundle(args.package,args.decoder,args.output)
    # Full disk-format audit is separate from preview selection.
    validation={}
    for e in b.entries.values():
        ext=Path(e['name']).suffix
        reader={'.mdl':model,'.road':road,'.txr':texture_levels}.get(ext)
        if reader:
            reader(b.get(e['name']));validation[ext]=validation.get(ext,0)+1
    b.used={}
    audio={}
    # Convert the original samples once; browsers fetch/decode them only after a gesture.
    sound_names=[e['name'] for e in b.entries.values() if e['name'].endswith('.wav.ima')]
    for name in sound_names:
        encoded,info=wav(b.get(name));path=f'audio-{len(audio)}.wav';(b.output/path).write_bytes(encoded)
        audio[name]=dict(file=path,**info)
    cars=[]
    for name in ['500gt.car','mini.car','diablo.car']:
        fields,records=definition(b.get(name));objects=[b.instance(text(fields['model']))]
        if fields.get('interiorModel') and text(fields['interiorModel']):
            objects.append(b.instance(text(fields['interiorModel'])))
        for i in range(int(fields['numWheels'])):
            w=records[i];pos=vec(w['wheels.pos']);radius=float(w['wheels.radius'])
            objects.append(b.instance(text(w['wheels.model']),pos,(0,180 if pos[0]>0 else 0,0),
                                      (float(w['wheels.width']),radius,radius),int(w.get('wheels.texture','0'))))
        variants=[objects]
        for color in range(1,int(fields.get('numColors','1'))):
            extra=[b.instance(text(fields['model']),variant=color)]
            if fields.get('interiorModel') and text(fields['interiorModel']):extra.append(b.instance(text(fields['interiorModel']),variant=color))
            extra.extend(objects[-int(fields['numWheels']):]);variants.append(extra)
        cars.append(dict(name=text(fields['carName']),source=name,objects=objects,variants=variants,audio={k:b.resolve(text(fields[k])) for k in ['engineSample','hallSample']}))
    tracks=[]
    for source in ['city2.mapinfo','highspeed.mapinfo']:
        fields,records=definition(b.get(source));objects=[]
        for i in range(int(fields['numObjs'])):
            obj=records.get(i,{})
            if 'obj.model' not in obj:continue
            # Daytime only. Keep original map indexes across filtered records.
            if int(obj.get('obj.envFlags','0'),0) and not int(obj['obj.envFlags'],0)&1:continue
            name=text(obj['obj.model'])
            if name.endswith('.ent'):
                entity,_=definition(b.get(name));name=text(entity['model'])
            if not name.endswith('.mdl'):
                raise ValueError(f'Unsupported object in selected track {source}: {name}')
            instance=b.instance(name,vec(obj['obj.pos']),vec(obj['obj.dir']),variant=int(obj.get('obj.color','0')))
            instance['mapObject']=i;objects.append(instance)
        path=road(b.get(text(fields['road'])))
        bounds=[(min(p[i] for p in path),max(p[i] for p in path)) for i in range(3)]
        center=[sum(axis)/2 for axis in bounds]
        tracks.append(dict(name=text(fields['name']),source=source,objects=objects,
                           center=center,distance=900,probe=90.5,mapPath=[[p[0],p[2]] for p in path]))
    effects={name:b.texture(name) for name in ['spark.pct','exhaustsmoke.pct','exhaustfire.pct','smoke.pct','dirt.pct','tracks-tarmac.pct','tracks-dirt.pct','tracks-rain.pct']}
    # Original UI sprites, gauge variants, font atlas and authored map overviews.
    # UI asks for original top-resolution pixels, not the world-preview mip cap.
    font,_=definition(b.get('test.font'))
    ui_names={"background-clock.tif",text(font['fontTexture']),'tachoredline.tif','whitedot.pct','whitediamond.pct','cornersign.pct','wrongdirsign.pct','towsign.pct','goldmedal.pct','silvermedal.pct','bronzemedal.pct','stereo.pct','menupointer.tif','background.tif','menustripe.tif','background-options.tif','menulogo.tif','logo.pct','bar.tif','slider.tif','colorbevel.pct'}
    ui_names.update(re.findall(r'(?:gaugeTexture|pointerTexture)\s+"([^"\r\n]+)"',b.get('gauges.cfg').decode('mac_roman')))
    for track in tracks:
        fields,_=definition(b.get(track['source']))
        if int(fields.get('hasOverview','0')):ui_names.add(text(fields['overview']))
        ui_names.add(text(fields['image']))
    ui={name:b.texture(name,full_resolution=True) for name in sorted(ui_names)}
    # Runtime package mode can discover any stock car/map, not just the original
    # preview subset. Browsers cannot import legacy PICT/TIFF directly; ship checked
    # full-resolution pixel fallbacks for uncached base images only. Never apply
    # these to plug-in overrides. Preserve the existing legacy-banner limitation.
    for entry in b.entries.values():
        name=entry['name']
        if Path(name).suffix.lower() in {'.pct','.tif','.png'} and b.resolve(name).lower()==name.lower() and name.lower()!='banner.pct':
            b.texture(name,full_resolution=True)
    result=dict(version=7,cars=cars,tracks=tracks,effects=effects,ui=ui,audio=audio,
                meshes=b.meshes,textures=list(b.textures.values()),validation=validation,
                source_sha256=hashlib.sha256(b.data).hexdigest(),asset_hashes=b.used,warnings=b.warnings)
    (args.output/'scene.json').write_text(json.dumps(result,sort_keys=True,indent=2)+'\n')
    print(f'Validated {validation}; built {len(b.meshes)} meshes and {len(b.textures)} textures.')
    print(f'Bundle: {sum(p.stat().st_size for p in args.output.iterdir())/1048576:.1f} MiB')


if __name__=='__main__':main()
