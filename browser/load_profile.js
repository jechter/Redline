"use strict";

// Local-only loader instrumentation. CPU/WebGL timings are command submission,
// not GPU execution unless ?profileGPU=1 explicitly inserts glFinish boundaries.
(function (root) {
  class LoadProfile {
    constructor() {
      performance.setResourceTimingBufferSize?.(4096);
      this.start = performance.now();
      this.rows = new Map();
      this.files = [];
      this.phases = [];
      this.mode = 'generated';
      this.gpuSync = new URLSearchParams(location.search).get('profileGPU') === '1';
      this.wall = 0;
      this.navigationReadyMs = 0;
    }
    add(name, ms, bytes = 0) {
      const r = this.rows.get(name) || {
        stage: name,
        calls: 0,
        ms: 0,
        maxMs: 0,
        bytes: 0
      };
      r.calls++;
      r.ms += ms;
      r.maxMs = Math.max(r.maxMs, ms);
      r.bytes += bytes;
      this.rows.set(name, r);
    }
    sync(name, fn, bytes = 0) {
      const t = performance.now();
      try {
        return fn();
      } finally {
        this.add(name, performance.now() - t, bytes);
      }
    }
    async async(name, fn, bytes = 0) {
      const t = performance.now();
      try {
        return await fn();
      } finally {
        this.add(name, performance.now() - t, bytes);
      }
    }
    phase(name) {
      this.phases.push({
        name,
        ms: performance.now() - this.start
      });
    }
    finish() {
      this.wall = performance.now() - this.start;
      this.navigationReadyMs = performance.now();
      this.phase('loader ready');
      this.render();
      console.table(this.report().stages);
    }
    report() {
      return {
        version: 1,
        mode: this.mode,
        archive: this.archive,
        userAgent: navigator.userAgent,
        wallMs: this.wall || performance.now() - this.start,
        navigationToReadyMs: this.navigationReadyMs || performance.now(),
        capturedMs: performance.now() - this.start,
        memory: this.memory?.(),
        nativePackageDecode: this.nativeDecode?.(),
        nativeTextureUploads: this.nativeTextures?.(),
        gpuSynchronization: this.gpuSync,
        notes: ['Stage totals are cumulative since bootstrap, including later on-demand loads/audio; wallMs ends at loader-ready.', 'Stage totals can overlap or nest; do not sum them as elapsed time.', 'GPU upload times measure CPU submission unless gpuSynchronization is true. Synchronized timings perturb loading.', 'HTTP timing includes server/filesystem and browser scheduling, not just transfer.', 'Browser cache behaviour is recorded via Resource Timing where available.'],
        stages: [...this.rows.values()].map(r => ({
          ...r,
          ms: +r.ms.toFixed(3),
          maxMs: +r.maxMs.toFixed(3)
        })),
        phases: this.phases,
        files: this.files,
        resources: performance.getEntriesByType('resource').map(e => ({
          name: e.name,
          duration: e.duration,
          responseStart: e.responseStart - e.startTime,
          transferSize: e.transferSize,
          encodedBodySize: e.encodedBodySize,
          decodedBodySize: e.decodedBodySize
        }))
      };
    }
    render() {
      const el = document.getElementById('loadProfile');
      if (el) el.textContent = `${this.mode} · ready in ${(this.wall / 1000).toFixed(2)} s${this.gpuSync ? ' · GPU synchronization enabled' : ''}\n` + (this.archive ? `Base archive: ${this.archive.source} · ${this.archive.cache}\n` : '') + (this.nativeDecode ? `Archive decompression: ${this.nativeDecode().decompressionMs.toFixed(1)} ms (${this.nativeDecode().entries} entries)\n` : '') + [...this.rows.values()].map(r => `${r.stage}: ${r.ms.toFixed(1)} ms (${r.calls} calls, ${(r.bytes / 1048576).toFixed(2)} MiB)`).join('\n');
    }
    download() {
      const url = URL.createObjectURL(new Blob([JSON.stringify(this.report(), null, 2)], {
        type: 'application/json'
      }));
      const a = document.createElement('a');
      a.href = url;
      a.download = 'redline-loading-profile.json';
      a.click();
      setTimeout(() => URL.revokeObjectURL(url), 1000);
    }
  }
  root.RedlineLoadProfile = LoadProfile;
})(globalThis);
