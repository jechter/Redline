"""Synthetic original-format plugin referencing stock physics; output is ignored."""
import struct,sys,re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools/asset'))
from build_preview import Bundle
b=Bundle(Path('data.redplug'),Path('build/native/tools/asset/libredline_lzrw3a.so'),Path('build/proof'))
def edit(data,**changes):
 s=data.decode('mac_roman')
 for key,value in changes.items():
  s,n=re.subn(r'(?m)^'+key+r'[^\r\n]*',key+' '+value,s)
  if not n:s+='\r'+key+' '+value+'\r'
 return s.encode('mac_roman')
car=edit(b.get('mini.car'),carName='"Plug-in Mini %n"',model='"plug-test.mdl"',builtIn='0',challengeRequirements='0')
track=edit(b.get('city2.mapinfo'),name='"Plug-in City %s"',builtIn='0',challengeRequirements='0')
# One original-format triangle/material, original DXT1 mip chain, no invented package codec.
model=struct.pack('>6If',3,1,3,1,1,0,2)+struct.pack('>12f',-1,0,0,1,0,0,0,1,0,0,0,-1)+struct.pack('>6f',0,0,1,0,.5,1)
model+=struct.pack('>13i',1,1,1,1,0,2,1,2,0,3,1,3,0)+b'plug-test.txr\0'.ljust(32,b'\0')+struct.pack('>IIf9f',0,1,0,*([1]*9))
levels=[]
for i in range(3):
 w=max(1,4>>i);payload=b'\x1f\xf8\0\0\0\0\0\0';levels.append(struct.pack('>9I',8,0xde1,i,0x83f1,w,w,0,0x1908,0x1401)+payload)
offset=4+4*len(levels);offsets=[]
for level in levels:offsets.append(offset);offset+=len(level)
txr=struct.pack('>I',len(levels))+struct.pack('>3I',*offsets)+b''.join(levels)
files={'plug-mini.car':car,'plug-city.mapinfo':track,'plug-test.mdl':model,'plug-test.txr':txr,'mini.car':edit(car,carName='"MUST NOT REPLACE"')}
# Also exercise custom original-sample audio, rather than a preconverted WAV.
files['plug-engine.wav.ima']=b.get('mini-engine.wav') if 'mini-engine.wav' in b.entries else b.get(next(iter([x for x in b.entries if x.endswith('.wav.ima')])))
car=edit(car,engineSample='"plug-engine.wav"');files['plug-mini.car']=car
out=bytearray(b'R3Dl1n3\0'+struct.pack('>4I',len(files),1,0,0)+bytes(268*len(files)))
for i,(name,data) in enumerate(files.items()):
 struct.pack_into('>III256s',out,24+i*268,len(out),len(data),len(data)+4,name.encode('mac_roman'))
 out+=b'\1\0\0\0'+data
path=Path('build/proof/fixture.redplug');path.write_bytes(out);print(path)
