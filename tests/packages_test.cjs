"use strict";

// Pure browser-bridge checks without a server or GPU.
const assert = require('node:assert/strict');
require('../browser/packages.js');
const {
  definition,
  packageSound
} = RedlinePackages;
const [f, records] = definition(new TextEncoder().encode('NUMWHEELS 4\rcarName "A; B" ; comment\r#0\rWHEELS.RADIUS 0.3\r'));
assert.equal(f.numWheels, '4');
assert.equal(f.carName, '"A; B"');
assert.equal(records[0]['wheels.radius'], '0.3');
const context = {
  createBuffer(channels, length, sampleRate) {
    const data = Array.from({
      length: channels
    }, () => new Float32Array(length));
    return {
      length,
      sampleRate,
      numberOfChannels: channels,
      getChannelData: i => data[i]
    };
  }
};
const ima = new Uint8Array(18),
  iv = new DataView(ima.buffer);
ima.set([97, 115, 110, 100]);
iv.setUint32(4, 4);
iv.setUint32(8, 22050 * 65536);
ima.set([109, 73, 77, 65], 12);
ima.set([0x56, 0x78], 16);
assert.deepEqual(Array.from(packageSound(ima, context).getChannelData(0)).map(x => Math.round(x * 32768)), [8, 25, 59, 54]);
assert.throws(() => packageSound(ima.subarray(0, 17), context), /invalid/);
const aiff = new Uint8Array(58),
  v = new DataView(aiff.buffer),
  tag = (p, s) => aiff.set(new TextEncoder().encode(s), p);
tag(0, 'FORM');
v.setUint32(4, 50);
tag(8, 'AIFF');
tag(12, 'COMM');
v.setUint32(16, 18);
v.setUint16(20, 1);
v.setUint32(22, 2);
v.setUint16(26, 16);
v.setUint16(28, 16397);
v.setUint32(30, 0xac440000);
tag(38, 'SSND');
v.setUint32(42, 12);
v.setInt16(54, -32768);
v.setInt16(56, 16384);
assert.deepEqual(Array.from(packageSound(aiff, context).getChannelData(0)), [-1, .5]);
console.log('PASS: case-insensitive original definition fields, quoted semicolon handling, high-nibble-first mIMA and AIFF PCM audio bridge.');
