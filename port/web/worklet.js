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
    const saved = options.processorOptions.saved;    // SAVE: lo guardado en el navegador, al encender
    if (saved && saved.length) {
      new Uint8Array(this.x.memory.buffer, this.x.web_save_buf(), saved.length).set(saved);
      this.x.web_load(saved.length);
    }
    const theme = options.processorOptions.theme;    // el theme de la última vez (-1: ninguno) y la pantalla de entrada
    this.x.web_boot(Number.isInteger(theme) ? theme : -1);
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
    else if (m.t === 'saved') x.web_saved(m.ok ? 1 : 0);   // la página ya lo guardó: "SAVED"
  }

  process(inputs, outputs) {
    const out = outputs[0], n = out[0].length, x = this.x;
    const p = x.web_render(n);
    const lr = new Float32Array(x.memory.buffer, p, n * 2);
    out[0].set(lr.subarray(0, n));
    if (out[1]) out[1].set(lr.subarray(n, 2 * n));
    this.frames += n;
    const ns = x.web_save_take();                   // SAVE: a la página, que lo guarda en el navegador
    if (ns > 0) this.port.postMessage({ t: 'save', bytes: Array.from(new Uint8Array(x.memory.buffer, x.web_save_buf(), ns)) });
    const th = x.web_theme_take();                  // GLO: el theme, a la página
    if (th >= 0) this.port.postMessage({ t: 'theme', theme: th });
    if (this.frames >= this.nextFrame) {
      this.nextFrame = this.frames + sampleRate / 60;
      if (x.moine_frame(Math.floor(this.frames * 1000 / sampleRate))) {
        const px = new Uint8ClampedArray(x.memory.buffer, x.web_rgba(), 240 * 240 * 4).slice();
        this.port.postMessage({ t: 'fb', px, keys: x.moine_key_leds(), dim: x.moine_key_dim(), btns: x.moine_button_leds() }, [px.buffer]);
      }
    }
    return true;
  }
}
registerProcessor('moine', MoineProcessor);
