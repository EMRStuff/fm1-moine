// Moine en el navegador: el motor (WebAssembly) dentro de un AudioWorklet, el hilo del audio.
// Como en el FM-1, el audio marca el tiempo: cada 1/60 s de sonido se pide un fotograma (moine_frame)
// y, si cambió, la pantalla se manda a la página. La página manda teclas, botones y ruedas por el port.
class MoineProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const mod = new WebAssembly.Module(options.processorOptions.wasm);
    const imports = {};                         // el motor no usa nada de fuera: lo que pida, vacío
    for (const im of WebAssembly.Module.imports(mod)) {
      (imports[im.module] = imports[im.module] || {})[im.name] = () => 0;
    }
    this.x = new WebAssembly.Instance(mod, imports).exports;
    if (this.x._initialize) this.x._initialize();
    this.x.moine_init(sampleRate);
    this.frames = 0;
    this.nextFrame = 0;
    this.port.onmessage = (e) => this.message(e.data);
  }

  message(m) {
    const x = this.x;
    if (m.t === 'key') x.moine_key(m.k, m.d, m.v || 100);
    else if (m.t === 'btn') x.moine_button(m.b, m.d);
    else if (m.t === 'enc') x.moine_encoder(m.e, m.d);
    else if (m.t === 'master') x.web_master(m.v);
    else if (m.t === 'panic') x.moine_panic();
  }

  process(inputs, outputs) {
    const out = outputs[0], n = out[0].length, x = this.x;
    const p = x.web_render(n);
    const lr = new Float32Array(x.memory.buffer, p, n * 2);
    out[0].set(lr.subarray(0, n));
    if (out[1]) out[1].set(lr.subarray(n, 2 * n));
    this.frames += n;
    if (this.frames >= this.nextFrame) {
      this.nextFrame = this.frames + sampleRate / 60;
      if (x.moine_frame(Math.floor(this.frames * 1000 / sampleRate))) {
        const px = new Uint8ClampedArray(x.memory.buffer, x.web_rgba(), 240 * 240 * 4).slice();
        this.port.postMessage({ t: 'fb', px, keys: x.moine_key_leds(), btns: x.moine_button_leds() }, [px.buffer]);
      }
    }
    return true;
  }
}
registerProcessor('moine', MoineProcessor);
