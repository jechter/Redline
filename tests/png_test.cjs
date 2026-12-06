const assert=require('node:assert/strict'),zlib=require('node:zlib');require('../browser/png.js');
function crc(b){let n=0xffffffff;for(const x of b){n^=x;for(let i=0;i<8;i++)n=n&1?0xedb88320^(n>>>1):n>>>1;}return(n^0xffffffff)>>>0;}
function chunk(type,data){const b=Buffer.alloc(data.length+12);b.writeUInt32BE(data.length);b.write(type,4);data.copy(b,8);b.writeUInt32BE(crc(b.subarray(4,-4)),b.length-4);return b;}
function png(width,height,type,raw,extra=[],depth=8,interlace=0){const h=Buffer.alloc(13);h.writeUInt32BE(width);h.writeUInt32BE(height,4);h[8]=depth;h[9]=type;h[12]=interlace;return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',h),...extra,chunk('IDAT',zlib.deflateSync(raw)),chunk('IEND',Buffer.alloc(0))]);}
(async()=>{
const width=3,height=5,row=width*4,actual=Buffer.from(Array.from({length:row*height},(_,i)=>(i*31+17)&255));actual.set([91,72,43,0],0);const filtered=Buffer.alloc((row+1)*height),paeth=(a,b,c)=>{const p=a+b-c,x=Math.abs(p-a),y=Math.abs(p-b),z=Math.abs(p-c);return x<=y&&x<=z?a:y<=z?b:c;};
for(let y=0;y<height;y++){filtered[y*(row+1)]=y;for(let x=0;x<row;x++){const a=x>=4?actual[y*row+x-4]:0,b=y?actual[(y-1)*row+x]:0,c=y&&x>=4?actual[(y-1)*row+x-4]:0,p=y===1?a:y===2?b:y===3?(a+b)>>1:y===4?paeth(a,b,c):0;filtered[y*(row+1)+1+x]=(actual[y*row+x]-p)&255;}}
const image=png(width,height,6,filtered);assert.deepEqual((await RedlinePNG.decode(image)).pixels,new Uint8Array(actual));
assert.deepEqual((await RedlinePNG.decode(png(2,1,2,Buffer.from([0,5,6,7,9,10,11]),[chunk('tRNS',Buffer.from([0,5,0,6,0,7]))]))).pixels,new Uint8Array([5,6,7,0,9,10,11,255]));
assert.deepEqual((await RedlinePNG.decode(png(2,1,3,Buffer.from([0,0,1]),[chunk('PLTE',Buffer.from([10,20,30,40,50,60])),chunk('tRNS',Buffer.from([0,128]))]))).pixels,new Uint8Array([10,20,30,0,40,50,60,128]));
assert.deepEqual((await RedlinePNG.decode(png(2,1,0,Buffer.from([0,17,42]),[chunk('tRNS',Buffer.from([0,17]))]))).pixels,new Uint8Array([17,17,17,0,42,42,42,255]));
assert.deepEqual((await RedlinePNG.decode(png(1,1,4,Buffer.from([0,25,128])))).pixels,new Uint8Array([25,25,25,128]));
const broken=Buffer.from(image);broken[broken.length-1]^=1;assert.throws(()=>RedlinePNG.inspect(broken),/CRC/);assert.throws(()=>RedlinePNG.inspect(image.subarray(0,-8)),/Truncated/);
for(const bad of [png(5000,1,6,Buffer.alloc(5)),png(1,1,6,Buffer.alloc(5),[],16),png(1,1,6,Buffer.alloc(5),[],8,1)])assert.throws(()=>RedlinePNG.inspect(bad));
await assert.rejects(()=>RedlinePNG.decode(png(1,1,6,Buffer.alloc(10000))),/exceeds/);await assert.rejects(()=>RedlinePNG.decode(png(1,1,6,Buffer.alloc(3))),/Truncated/);await assert.rejects(()=>RedlinePNG.decode(png(1,1,6,Buffer.from([5,0,0,0,0]))),/filter/);
require('../browser/packages.js');const bridge=Object.create(RedlinePackages.PackageScene.prototype);Object.assign(bridge,{names:new Map([['null.raw',0],['broken.png',1]]),base:{textures:[{name:'null.raw',width:1,height:1,file:'null.rgba'}]},scene:{textures:[]},textureNames:new Map(),warnings:[],r:{_rl_asset_origin:ref=>ref===0?0:1},get:()=>new Uint8Array(64)});
const warn=console.warn;try{console.warn=()=>{};assert.equal(bridge.texture('absent.png'),0);}finally{console.warn=warn;}assert.equal(bridge.warnings.length,1);assert.throws(()=>bridge.texture('broken.png'),/PNG broken.png/);assert.equal(bridge.warnings.length,1);
console.log('PASS: PNG filters 0–4, exact RGB/RGBA/gray/gray-alpha/indexed pixels, tRNS and hidden RGB/alpha, CRC/truncation/format/dimension/inflate bounds.');
})().catch(e=>{console.error(e);process.exit(1)});
