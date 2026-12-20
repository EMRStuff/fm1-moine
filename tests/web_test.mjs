// Prueba de la versión web sin navegador (Node): carga port/web/worklet.js tal cual, con lo mínimo de un
// AudioWorklet alrededor, le da build/web/moine.wasm y comprueba silencio, pantalla y la rueda MASTER. También
// comprueba que el JavaScript de la página se puede leer (sin errores de sintaxis).
//   node tests/web_test.mjs
import { readFileSync } from "node:fs";
import vm from "node:vm";

let fails = 0;
const ok = (cond, what) => { console.log(`  ${cond ? "ok" : "FALLO"} ${what}`); if (!cond) fails++; };

// lo que un AudioWorklet le da al procesador
const SR = 48000;
let Processor = null;
class FakePort { constructor() { this.sent = []; this.onmessage = null; } postMessage(m) { this.sent.push(m); } }
const scope = {
  sampleRate: SR,
  AudioWorkletProcessor: class { constructor() { this.port = new FakePort(); } },
  registerProcessor: (name, cls) => { if (name === "moine") Processor = cls; },
  WebAssembly, Float32Array, Uint8ClampedArray, Math,
};
vm.runInNewContext(readFileSync("port/web/worklet.js", "utf8"), scope);
ok(Processor !== null, "el worklet registra 'moine'");

const wasm = readFileSync("build/web/moine.wasm");
const mod = new WebAssembly.Module(wasm);
ok(WebAssembly.Module.imports(mod).length === 0, `el motor no pide nada de fuera (${WebAssembly.Module.imports(mod).map(i => i.name).join(",") || "nada"})`);

const p = new Processor({ processorOptions: { wasm: wasm.buffer.slice(wasm.byteOffset, wasm.byteOffset + wasm.byteLength) } });
const out = [[new Float32Array(128), new Float32Array(128)]];
const run = (blocks) => { let peak = 0; for (let i = 0; i < blocks; i++) { p.process([], out); for (const s of out[0][0]) peak = Math.max(peak, Math.abs(s)); } return peak; };

ok(run(40) < 0.001, "silencio al arrancar");
const frames = p.port.sent.filter(m => m.t === "fb");
ok(frames.length > 0 && frames[0].px.length === 240 * 240 * 4, "la pantalla llega a la página (240x240 RGBA)");

// una tecla golpea la voz de madera, que se apaga sola; MASTER llega al motor y se ve en pantalla
p.port.onmessage({ data: { t: "key", k: 7, d: 1, v: 100 } });
ok(run(40) > 0.1, "una tecla suena (madera)");
p.port.onmessage({ data: { t: "key", k: 7, d: 0 } });
run(2000);
ok(run(40) < 0.001, "y se apaga sola");
p.port.onmessage({ data: { t: "master", v: 3277 } });     // la primera lectura, al arrancar: sin mensaje
const before = p.port.sent.length;
run(20);
p.port.onmessage({ data: { t: "master", v: 2048 } });
run(20);
ok(p.port.sent.length > before, "mover MASTER redibuja la pantalla (el volumen se ve)");
p.port.onmessage({ data: { t: "enc", e: 2, d: 1 } });
ok(run(20) < 0.001, "girar una rueda no hace ruido");

// el JavaScript de la página: que se pueda leer
const page = readFileSync("build/web/index.html", "utf8");
const scripts = [...page.matchAll(/<script(?: [^>]*)?>([\s\S]*?)<\/script>/g)].filter(m => !m[0].includes('type="text/plain"'));
let parsed = 0;
for (const s of scripts) { try { new vm.Script(s[1]); parsed++; } catch (e) { console.log("   ", e.message); } }
ok(parsed === scripts.length && parsed > 0, `el JavaScript de la página se lee sin errores (${parsed} bloque)`);
ok(!page.includes("__WASM_B64__") && !page.includes("/*__WORKLET__*/"), "la página lleva el motor y el worklet dentro");

console.log(fails ? `${fails} fallos` : "web: todo bien");
process.exit(fails ? 1 : 0);
