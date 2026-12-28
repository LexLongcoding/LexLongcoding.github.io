class MidnightZero extends AudioWorkletProcessor {
  constructor(o) {
    super();
    const mod = new WebAssembly.Module(o.processorOptions.wasm), imports = {};
    for (const i of WebAssembly.Module.imports(mod)) (imports[i.module] ||= {})[i.name] = () => 0;
    const x = this.x = new WebAssembly.Instance(mod, imports).exports;
    x._initialize(); x.init(sampleRate); this.views(); this.frames = 0; this.recs = 0; this.was = 0;
    this.port.onmessage = e => this.on(e.data);
  }
  views() {
    const x = this.x, b = this.buf = x.memory.buffer;
    this.P = new Float32Array(b, x.params()); this.L = new Float32Array(b, x.outL(), 128); this.R = new Float32Array(b, x.outR(), 128); this.S = new Float32Array(b, x.scopePtr(), 512);
  }
  on(m) {
    const x = this.x;
    switch (m[0]) {
      case 'set': this.P[m[1]] = m[2]; break;
      case 'all': if (m[2]) x.allOff(); this.P.set(m[1]); x.snap(); break;
      case 'on': x.noteOn(m[1], m[2]); break;
      case 'off': x.noteOff(m[1]); break;
      case 'hit': x.hit(m[1], m[2], m[3]); break;
      case 'pattern': {   // a whole slot: velocity, probability, roll, shift (16 x 64 each), length, swing, amount
        const [, slot, a] = m; x.seqClear(slot);
        for (let t = 0; t < 16; ++t) {
          for (let s = 0; s < 64; ++s) { const i = t * 64 + s; if (a.v[i]) x.seqSet(slot, 0, t, s, a.v[i]); if (a.p[i] !== 100) x.seqSet(slot, 1, t, s, a.p[i]); if (a.r[i]) x.seqSet(slot, 2, t, s, a.r[i]); if (a.h[i]) x.seqSet(slot, 3, t, s, a.h[i]); }
          x.seqSet(slot, 4, t, 0, a.len[t]); x.seqSet(slot, 5, t, 0, a.sw[t]);
        }
        x.seqSet(slot, 6, 0, 0, a.shuffle); break;
      }
      default: x[m[0]](...m.slice(1));   // bend, wheel, pressure, sustain, setMode, allOff, panic, seq...
    }
  }
  process(_, outs) {
    const x = this.x, o = outs[0], n = o[0].length;
    x.process(n);
    if (this.buf !== x.memory.buffer) this.views();
    o[0].set(n === 128 ? this.L : this.L.subarray(0, n)); if (o[1]) o[1].set(n === 128 ? this.R : this.R.subarray(0, n));
    if (x.recCount() !== this.recs) { this.recs = x.recCount(); this.port.postMessage({ rec: Array.from(new Int32Array(this.buf, x.recPtr(), 4)) }); }
    const playing = x.seqPlaying(); if (playing !== this.was) { this.was = playing; if (!playing) this.port.postMessage({ stopped: true }); }
    if ((this.frames += n) >= sampleRate / 40) {
      this.frames = 0; const at = x.scopeAt(), s = new Float32Array(512);
      s.set(this.S.subarray(at)); s.set(this.S.subarray(0, at), 512 - at);
      this.port.postMessage([s, x.takePeak(), x.voices(), x.arpLed(), x.seqNow(), x.seqSongPos(), x.takeHits(), Array.from({ length: 16 }, (_, t) => x.seqStep(t)), Array.from({ length: 8 }, (_, o) => x.opLevel(o))], [s.buffer]);
    }
    return true;
  }
}
registerProcessor('midnight-zero', MidnightZero);
