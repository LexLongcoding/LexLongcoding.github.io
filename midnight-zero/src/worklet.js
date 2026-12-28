class MidnightZero extends AudioWorkletProcessor {
  constructor(o) {
    super();
    const mod = new WebAssembly.Module(o.processorOptions.wasm), imports = {};
    for (const i of WebAssembly.Module.imports(mod)) (imports[i.module] ||= {})[i.name] = () => 0;
    const x = this.x = new WebAssembly.Instance(mod, imports).exports;
    x._initialize(); x.init(sampleRate); this.views(); this.frames = 0;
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
      default: x[m[0]](m[1]);   // bend, wheel, pressure, sustain, setMode, allOff, panic
    }
  }
  process(_, outs) {
    const x = this.x, o = outs[0], n = o[0].length;
    x.process(n);
    if (this.buf !== x.memory.buffer) this.views();
    o[0].set(n === 128 ? this.L : this.L.subarray(0, n)); if (o[1]) o[1].set(n === 128 ? this.R : this.R.subarray(0, n));
    if ((this.frames += n) >= sampleRate / 40) {
      this.frames = 0; const at = x.scopeAt(), s = new Float32Array(512);
      s.set(this.S.subarray(at)); s.set(this.S.subarray(0, at), 512 - at);
      this.port.postMessage([s, x.takePeak(), x.voices(), x.arpLed()], [s.buffer]);
    }
    return true;
  }
}
registerProcessor('midnight-zero', MidnightZero);
