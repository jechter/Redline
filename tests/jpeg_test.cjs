'use strict';
const assert=require('node:assert/strict');require('../browser/jpeg.js');
const segment=(marker,data)=>Buffer.concat([Buffer.from([255,marker,(data.length+2)>>8,(data.length+2)&255]),data]);
function jpeg({width=2,height=1,depth=8,channels=3,frame=192,extra=[]}={}){const f=Buffer.alloc(6+3*channels);f[0]=depth;f.writeUInt16BE(height,1);f.writeUInt16BE(width,3);f[5]=channels;for(let i=0;i<channels;i++)f.set([i+1,17,0],6+3*i);const s=Buffer.from([1,1,0,0,63,0]);return Buffer.concat([Buffer.from([255,216]),...extra,segment(frame,f),segment(218,s),Buffer.from([1,255,0,2,255,208,3,255,217])]);}
(async()=>{
 for(const frame of [192,193,194])assert.deepEqual(RedlineJPEG.inspect(jpeg({frame})),{width:2,height:1});assert.deepEqual(RedlineJPEG.inspect(jpeg({channels:1})),{width:2,height:1});
 for(const input of [Buffer.alloc(5),jpeg().subarray(0,-2),Buffer.concat([jpeg(),Buffer.from([0])]),jpeg({width:0}),jpeg({width:5000}),jpeg({height:5000}),jpeg({depth:12}),jpeg({channels:4}),jpeg({frame:195}),jpeg({extra:[Buffer.from([255,225,255,255])]})])assert.throws(()=>RedlineJPEG.inspect(input));
 // The browser-only decoder is replaced with a sink here: verify sanitization,
 // options, dimension checks and cleanup independently of any image codec.
 const metadata=[segment(225,Buffer.from('Exif\0\0orientation')),segment(226,Buffer.from('ICC_PROFILE\0profile')),segment(238,Buffer.from('Adobe-color-transform'))];let closed=0,canvas;
 global.createImageBitmap=async(blob,options)=>{const bytes=Buffer.from(await blob.arrayBuffer());assert.ok(!bytes.includes('Exif')&&!bytes.includes('ICC_PROFILE'));assert.ok(bytes.includes('Adobe-color-transform'));assert.equal(options.colorSpaceConversion,'none');assert.equal(options.imageOrientation,'none');return {width:2,height:1,close(){closed++;}}};
 global.OffscreenCanvas=class{constructor(width,height){this.width=width;this.height=height;canvas=this;}getContext(){return {drawImage(){},getImageData(){return {data:new Uint8ClampedArray([10,20,30,255,40,50,60,255])};}}}};
 const result=await RedlineJPEG.decode(jpeg({extra:metadata}));assert.deepEqual([...result.pixels],[10,20,30,255,40,50,60,255]);assert.equal(closed,1);assert.equal(canvas.width,0);assert.equal(canvas.height,0);
 global.createImageBitmap=async()=>({width:3,height:1,close(){closed++;}});await assert.rejects(()=>RedlineJPEG.decode(jpeg()),/dimension mismatch/);assert.equal(closed,2);
 require('../browser/packages.js');const bridge=Object.create(RedlinePackages.PackageScene.prototype);Object.assign(bridge,{names:new Map([['test.jpg',0]]),base:{textures:[]},scene:{textures:[]},textureNames:new Map(),r:{_rl_asset_origin:()=>1},get:()=>jpeg()});assert.equal(bridge.texture('TEST.JPG'),0);assert.equal(bridge.scene.textures[0].jpeg,true);assert.equal(bridge.scene.textures[0].width,2);bridge.names.set('broken.jpg',1);bridge.get=()=>new Uint8Array([255,216,255,217]);assert.throws(()=>bridge.texture('broken.jpg'),/JPEG broken.jpg/);
 console.log('PASS: JPEG sequential/progressive/gray headers, marker/scan/range/dimension/format bounds, metadata policy, opaque pixel readback, cleanup/dimension mismatch and package bridge.');
})().catch(error=>{console.error(error);process.exit(1)});
