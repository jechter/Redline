const assert=require('node:assert/strict');require('../browser/packages.js');
function pack(names=['a.note']){const end=24+names.length*268,b=Buffer.alloc(end+names.length*5);b.write('R3Dl1n3\0',0,'binary');b.writeUInt32BE(names.length,8);for(let i=0;i<names.length;i++){const p=24+i*268;b.writeUInt32BE(end+i*5,p);b.writeUInt32BE(1,p+4);b.writeUInt32BE(5,p+8);b.write(names[i],p+12);b[end+i*5]=1;b[end+i*5+4]=65;}return b;}
(async()=>{const file=(b,name='test.redplug')=>new File([b],name);const good=pack();await RedlinePackages.validate([file(good,'Plugin.REDPLUG')]);
for(const bad of [Buffer.alloc(24),good.subarray(0,40),pack(['../bad']),pack(['a.note','A.note']),pack(['x'.repeat(32)])])await assert.rejects(()=>RedlinePackages.validate([file(bad)]));
const overlap=pack(['a.note','b.note']);overlap.writeUInt32BE(overlap.readUInt32BE(24),24+268);await assert.rejects(()=>RedlinePackages.validate([file(overlap)]),/Overlapping/);
const empty=Buffer.alloc(292);empty.write('R3Dl1n3\0',0,'binary');empty.writeUInt32BE(1,8);await assert.rejects(()=>RedlinePackages.validate([file(empty)]),/Empty/);
await assert.rejects(()=>RedlinePackages.validate([file(good,'not.txt')]),/redplug/);await assert.rejects(()=>RedlinePackages.validate([file(good,'a.redplug'),file(good,'A.REDPLUG')]),/Duplicate/);await assert.rejects(()=>RedlinePackages.validate(Array.from({length:17},(_,i)=>file(good,i+'.redplug'))),/16/);
const huge=file(good);Object.defineProperty(huge,'size',{value:129*1048576});await assert.rejects(()=>RedlinePackages.validate([huge]),/128 MiB/);
console.log('PASS: dropped-package header/directory/name/range/overlap validation, extension/case handling, duplicate batch and size/count bounds.');})().catch(e=>{console.error(e);process.exit(1)});
