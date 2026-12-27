// La pantalla de Instrumento contra su referencia (docs/referencia/pantalla-v16.html), en Chrome sin ventana.
//
//   node tools/screen_ref.mjs font       saca las cifras de tempo y swing tal como las dibuja Chrome
//                                        (bold 15px ui-monospace, Consolas, ...) -> core/scene_font.h
//   node tools/screen_ref.mjs words      las palabras JAM (blanco) y SEQ (rosa) del recuadro de abajo, y SAVED, con la
//                                        misma letra que el tempo -> core/scene_words.h
//   node tools/screen_ref.mjs letters    las letras de los nombres de las notas (C, F#...) encima del reloj 4
//                                        abajo (DISENO.md 4.8), con la letra del tempo -> core/scene_letters.h
//   node tools/screen_ref.mjs splash     las letras pequeñas de la pantalla de entrada (versión y firma), con la letra
//                                        del tempo -> core/splash_font.h
//   node tools/screen_ref.mjs notes      lo mismo con notas (play): cuerda, placa, metal y cristal, unos
//                                        fotogramas después de tocar -> build/screen/nota_XX.png. La
//                                        referencia usa el mismo Math.random con semilla que el motor.
//   node tools/screen_ref.mjs hud        el marcador (tempo y swing) y los relojes con varios valores (ORDEN 3)
//   node tools/screen_ref.mjs compare    captura la referencia y el motor (build/host/moine_host) con Materia
//                                        en 0, 24, 30, 45, 55, 62,5, 81 y 100 % y las pone lado a lado:
//                                        build/screen/materia_XX.png
//                                        (referencia | Moine | Moine en RGB565 | diferencia x4)
//
// La referencia NO se toca: se copia a build/screen/ con un añadido que la mueve fotograma a fotograma
// (40 ms cada uno, como el motor) y vuelca el lienzo. Chrome: variable CHROME o la ruta de Windows/Linux.
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";

const ROOT = path.resolve(path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, "$1")), "..");
const OUT = path.join(ROOT, "build", "screen");
fs.mkdirSync(OUT, { recursive: true });
const CHROME = process.env.CHROME || [
    "C:/Program Files/Google/Chrome/Application/chrome.exe",
    "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
    "/usr/bin/google-chrome", "/usr/bin/chromium", "/usr/bin/chromium-browser",
].find((p) => fs.existsSync(p));
const FONT = "bold 15px ui-monospace,Consolas,Menlo,monospace";   // el de la referencia
const C = [255, 140, 226];

function chrome(html, name) {                        // abre la página y devuelve lo que deja en <pre id=out>
    const file = path.join(OUT, name);
    fs.writeFileSync(file, html);
    const dom = execFileSync(CHROME, ["--headless=new", "--disable-gpu", "--no-sandbox", "--hide-scrollbars",
        "--force-device-scale-factor=1", "--virtual-time-budget=5000", "--dump-dom",
        "file:///" + file.replace(/\\/g, "/")], { encoding: "utf8", maxBuffer: 64 << 20 });
    const m = dom.match(/<pre id="out">([^<]*)<\/pre>/);
    if (!m) throw new Error("Chrome no devolvió nada para " + name);
    return m[1];
}

// ---- PNG y PPM mínimos -----------------------------------------------------------------------------
function png(file, w, h, rgb) {
    const raw = Buffer.alloc((w * 3 + 1) * h);
    for (let y = 0; y < h; y++) rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
    const chunk = (t, d) => {
        const b = Buffer.alloc(12 + d.length);
        b.writeUInt32BE(d.length, 0); b.write(t, 4); d.copy(b, 8);
        b.writeUInt32BE(zlib.crc32(Buffer.concat([Buffer.from(t), d])) >>> 0, 8 + d.length);
        return b;
    };
    const ihdr = Buffer.alloc(13);
    ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 2;
    fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr),
        chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}
function ppm(file) {                                 // P6 240 240 255
    const b = fs.readFileSync(file);
    let i = 0, n = 0;
    while (n < 4) {
        while (b[i] <= 32) i++;
        while (b[i] > 32) i++;
        n++;
    }
    return b.subarray(i + 1, i + 1 + 240 * 240 * 3);
}

// ---- 1. las cifras --------------------------------------------------------------------------------
function font() {
    // 6 sitios: los 3 del tempo (blanco, x = 10) y los 3 del swing (rosa, x = 10 + ancho del tempo).
    // Cada cifra se dibuja en su sitio, con espacios en los otros dos (letra monoespaciada: mismas posiciones).
    const page = `<!DOCTYPE html><meta charset="utf-8"><canvas id=c width=240 height=40></canvas><pre id="out"></pre>
<script>
const g=document.getElementById('c').getContext('2d');g.font=${JSON.stringify(FONT)};g.textBaseline='top';g.textAlign='left';
const w=g.measureText('100').width,res={w,slots:[]};
for(let s=0;s<6;s++){const x=s<3?10:10+w,col=s<3?'#fff':'rgb(${C.join(",")})',d=[];
 for(let n=0;n<10;n++){const t=[' ',' ',' '];t[s%3]=String(n);g.fillStyle='#000';g.fillRect(0,0,240,40);g.fillStyle=col;g.fillText(t.join(''),x,9);
  const p=g.getImageData(0,0,240,40).data,m=[];for(let i=0;i<240*40;i++)m.push(p[4*i]);d.push(m)}
 res.slots.push(d)}
document.getElementById('out').textContent=JSON.stringify(res);
</script>`;
    const res = JSON.parse(chrome(page, "font.html"));
    let out = `/* Moine: las cifras de tempo y swing de la pantalla de Instrumento, tal como las dibuja Chrome en la
 * referencia (docs/referencia/pantalla-v16.html: ${FONT}, textBaseline top).
 * Generado por tools/screen_ref.mjs font: no editar a mano. Cada sitio (3 del tempo en blanco, 3 del swing en
 * rosa) guarda la cobertura (0..255) de cada cifra en su posición exacta: Chrome suaviza distinto según el
 * color y la posición con decimales, así que cada sitio tiene la suya. Ancho del tempo: ${res.w} px. */
#pragma once
#include <stdint.h>
`;
    const boxes = [];
    let tables = "";
    res.slots.forEach((digits, s) => {
        let x0 = 240, y0 = 40, x1 = -1, y1 = -1;
        digits.forEach((m) => m.forEach((v, i) => {
            if (v) {
                const x = i % 240, y = (i / 240) | 0;
                x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
            }
        }));
        const w = x1 - x0 + 1, h = y1 - y0 + 1;
        boxes.push([x0, y0, w, h]);
        tables += `static const uint8_t SCENE_FONT_${s}[10][${h}][${w}] = {\n`;
        digits.forEach((m) => {
            tables += "    {";
            for (let y = y0; y <= y1; y++) {
                const row = [];
                for (let x = x0; x <= x1; x++) row.push(m[y * 240 + x]);
                tables += "{" + row.join(",") + "},";
            }
            tables += "},\n";
        });
        tables += "};\n";
    });
    out += `typedef struct { int16_t x, y, w, h; const uint8_t *mask; } scene_font_slot_t;   /* mask: [10][h][w] */\n`;
    out += tables;
    out += "static const scene_font_slot_t SCENE_FONT[6] = {\n" + boxes.map(([x, y, w, h], s) =>
        `    {${x}, ${y}, ${w}, ${h}, &SCENE_FONT_${s}[0][0][0]},`).join("\n") + "\n};\n";
    fs.writeFileSync(path.join(ROOT, "core", "scene_font.h"), out);
    console.log("core/scene_font.h: 6 sitios", boxes.map((b) => b.join("x")).join(" "), "ancho del tempo", res.w);
}

// ---- 1b. las palabras: JAM (blanco) y SEQ (rosa) del recuadro (DISENO.md 3, v1.5) y SAVED (DISENO.md 1) -------
export const WORD_X = 10, WORD_Y = 225;              // dónde empieza el texto (como el tempo: x = 10, textBaseline top)
export const SAVED_X1 = 230, SAVED_Y = 9;            // SAVED: arriba a la derecha, en la fila del tempo, acabando en x = 230
function words() {
    const page = `<!DOCTYPE html><meta charset="utf-8"><canvas id=c width=240 height=240></canvas><pre id="out"></pre>
<script>
const g=document.getElementById('c').getContext('2d');g.font=${JSON.stringify(FONT)};g.textBaseline='top';g.textAlign='left';
const res={w:g.measureText('JAM').width,m:[]};
for(const [t,col,x,y] of [['JAM','#fff',${WORD_X},${WORD_Y}],['SEQ','rgb(${C.join(",")})',${WORD_X},${WORD_Y}],
  ['SAVED','#fff',${SAVED_X1}-g.measureText('SAVED').width,${SAVED_Y}]]){g.fillStyle='#000';g.fillRect(0,0,240,240);g.fillStyle=col;
 g.fillText(t,x,y);const p=g.getImageData(0,0,240,240).data,m=[];for(let i=0;i<240*240;i++)m.push(p[4*i]);res.m.push(m)}
document.getElementById('out').textContent=JSON.stringify(res);
</script>`;
    const res = JSON.parse(chrome(page, "words.html"));
    let out = `/* Moine: las palabras de la pantalla, con la letra del tempo (${FONT}), tal como las dibuja Chrome:
 * JAM (blanco) y SEQ (rosa) en el recuadro de abajo a la izquierda (DISENO.md 3, v1.5; el texto en ${WORD_X}, ${WORD_Y}) y
 * SAVED (blanco, DISENO.md 1) arriba a la derecha, acabando en x = ${SAVED_X1}, en la fila del tempo (y = ${SAVED_Y}).
 * Generado por tools/screen_ref.mjs words: no editar a mano. La cobertura (0..255) de cada palabra; el color lo
 * pone quien dibuja (la de SEQ se mide sobre el rosa, por su rojo, que es 255: Chrome suaviza distinto según el color). */
#pragma once
#include "scene_font.h"
`;
    const boxes = [];
    res.m.forEach((m, k) => {
        let x0 = 240, y0 = 240, x1 = -1, y1 = -1;
        m.forEach((v, i) => {
            if (v) {
                const x = i % 240, y = (i / 240) | 0;
                x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
            }
        });
        const w = x1 - x0 + 1, h = y1 - y0 + 1;
        boxes.push([x0, y0, w, h]);
        out += `static const uint8_t SCENE_WORD_${k}[1][${h}][${w}] = {{\n`;
        for (let y = y0; y <= y1; y++) {
            const row = [];
            for (let x = x0; x <= x1; x++) row.push(m[y * 240 + x]);   // el rojo: blanco y rosa tienen 255 de rojo
            out += "    {" + row.join(",") + "},\n";
        }
        out += "}};\n";
    });
    out += "static const scene_font_slot_t SCENE_WORD[3] = {\n" + boxes.map(([x, y, w, h], k) =>
        `    {${x}, ${y}, ${w}, ${h}, &SCENE_WORD_${k}[0][0][0]},`).join("\n") +
        `\n};\n#define SCENE_WORD_W ${res.w}f                 /* lo que mide "JAM" (= "SEQ") */\n`;
    fs.writeFileSync(path.join(ROOT, "core", "scene_words.h"), out);
    console.log("core/scene_words.h:", boxes.map((b) => b.join(" ")).join(" | "), "ancho", res.w);
}

// ---- 1c. las letras de las notas (DISENO.md 4.8, v1.5) ---------------------------------------------
// Cada letra, en blanco, en un sitio entero (x = 10, y = WORD_Y): el motor las pone en su píxel redondeado
// (la letra es monoespaciada: avance fijo) y en tres filas a 15 px. Una caja común para todas.
// Las de la pantalla de entrada: más pequeñas, a un tamaño en el que cada letra avanza justo SPLASH_ADV píxeles
// (así todas caen en un píxel entero y se ven iguales). El color lo pone quien dibuja.
const SPLASH_CHARS = "0123456789abcdefghijklmnopqrstuvwxyz._-?", SPLASH_ADV = 7;
export const LETTERS = "CDEFGAB#";                  // los nombres en inglés, sin octava (Alberto, 22/12/2026)
function letters() { letterSet(LETTERS, FONT, "SCENE_LETTER", "scene_letters.h", `las letras de los nombres de las notas de la tira de abajo (DISENO.md 4.8, v1.5), con la letra del
 * tempo`, "letters"); }
function splash() { letterSet(SPLASH_CHARS, null, "SPLASH_LETTER", "splash_font.h", `las letras pequeñas de la pantalla de entrada (la versión y la firma), con la letra
 * del tempo`, "splash"); }
function letterSet(LETTERS, FONT, NAME, FILE, WHAT, CMD) {
    if (!FONT) {                                     // el tamaño cuyo avance es SPLASH_ADV
        const w = +chrome(`<!DOCTYPE html><meta charset="utf-8"><canvas id=c></canvas><pre id="out"></pre><script>
const g=document.getElementById('c').getContext('2d');g.font='bold 100px ui-monospace,Consolas,Menlo,monospace';
document.getElementById('out').textContent=g.measureText('0').width;</script>`, "size.html");
        FONT = `bold ${(SPLASH_ADV * 100 / w).toFixed(3)}px ui-monospace,Consolas,Menlo,monospace`;
    }
    const page = `<!DOCTYPE html><meta charset="utf-8"><canvas id=c width=240 height=240></canvas><pre id="out"></pre>
<script>
const g=document.getElementById('c').getContext('2d');g.font=${JSON.stringify(FONT)};g.textBaseline='top';g.textAlign='left';
const res={adv:g.measureText('0').width,m:[]};
for(const t of ${JSON.stringify(LETTERS)}){g.fillStyle='#000';g.fillRect(0,0,240,240);g.fillStyle='#fff';
 g.fillText(t,${WORD_X},${WORD_Y});const p=g.getImageData(0,0,240,240).data,m=[];for(let i=0;i<240*240;i++)m.push(p[4*i]);res.m.push(m)}
document.getElementById('out').textContent=JSON.stringify(res);
</script>`;
    const res = JSON.parse(chrome(page, "letters.html"));
    let x0 = 240, y0 = 240, x1 = -1, y1 = -1;
    res.m.forEach((m) => m.forEach((v, i) => {
        if (v) {
            const x = i % 240, y = (i / 240) | 0;
            x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
        }
    }));
    const w = x1 - x0 + 1, h = y1 - y0 + 1;
    let out = `/* Moine: ${WHAT} (${FONT}), tal como la dibuja Chrome en blanco con el texto en (${WORD_X}, ${WORD_Y}).
 * Generado por tools/screen_ref.mjs ${CMD}: no editar a mano. La cobertura (0..255) de cada letra en una caja
 * común de ${w} x ${h}, que empieza ${x0 - WORD_X} px a la derecha y ${y0 - WORD_Y} px por debajo de donde empieza el texto. */
#pragma once
#include <stdint.h>
#define ${NAME}_CHARS ${JSON.stringify(LETTERS)}
#define ${NAME}_W ${w}
#define ${NAME}_H ${h}
#define ${NAME}_DX ${x0 - WORD_X}
#define ${NAME}_DY ${y0 - WORD_Y}
#define ${NAME}_ADV ${res.adv}f                  /* el avance de cada letra */
static const uint8_t ${NAME}[${LETTERS.length}][${h}][${w}] = {
`;
    res.m.forEach((m, k) => {
        out += "    { /* " + LETTERS[k] + " */\n";
        for (let y = y0; y <= y1; y++) {
            const row = [];
            for (let x = x0; x <= x1; x++) row.push(m[y * 240 + x]);
            out += "        {" + row.join(",") + "},\n";
        }
        out += "    },\n";
    });
    out += "};\n";
    fs.writeFileSync(path.join(ROOT, "core", FILE), out);
    console.log("core/" + FILE + ":", LETTERS.length, "letras,", [x0, y0, w, h].join(" "), "avance", res.adv);
}

// ---- 2. la comparación ------------------------------------------------------------------------------
const MATERIA = [0, 24, 30, 45, 55, 62.5, 81, 100];
const FRAMES = 25;                                   // 1 s: antes de que la maqueta toque su primera nota (1,5 s)
const KNOBS = [80, 55, 20];                          // Golpe, Mano, Brasa: los de la referencia al cargar

function reference(m, frames = FRAMES, clicks = {}, name = null, set = {}) {
    const ref = fs.readFileSync(path.join(ROOT, "docs", "referencia", "pantalla-v16.html"), "utf8");
    // antes del guion: un reloj falso (fotogramas de 40 ms), Materia con decimales y el Math.random del motor
    // (xorshift32 con la misma semilla que core/scene.c)
    const pre = `<script>let __cb=null,__now=0;window.requestAnimationFrame=f=>{__cb=f};performance.now=()=>__now;
let __s=0x4D6F696E;Math.random=()=>{__s=(__s^(__s<<13))>>>0;__s=(__s^(__s>>>17))>>>0;__s=(__s^(__s<<5))>>>0;return (__s>>>8)/16777216};
document.getElementById('gr-0').step='any';document.getElementById('gr-0').value='${m}';
${Object.entries(set).map(([id, v]) => `document.getElementById('${id}').value='${v}';`).join("")}</script>`;
    const post = `<pre id="out"></pre><script>const __clicks=${JSON.stringify(clicks)};
for(let k=1;k<=${frames};k++){__now=40*k;const f=__cb;__cb=null;f(40*k);
 (__clicks[k]||[]).forEach(n=>document.querySelector('[data-n="'+n+'"]').click())}
const p=document.getElementById('gr-c').getContext('2d').getImageData(0,0,240,240).data,a=[];
for(let i=0;i<240*240;i++)a.push(String.fromCharCode(p[4*i],p[4*i+1],p[4*i+2]));
document.getElementById('out').textContent=btoa(a.join(''));</script>`;
    const i = ref.lastIndexOf("<script>");
    const j = ref.indexOf("</script>", i) + "</script>".length;
    const html = ref.slice(0, i) + pre + ref.slice(i, j) + post + ref.slice(j);
    return Buffer.from(chrome(html, name || `ref_${String(m).replace(".", "_")}.html`), "base64");
}

function hostRun(script) {
    fs.writeFileSync(path.join(OUT, "screen.txt"), script);
    let host = path.join(ROOT, "build", "host", "moine_host");
    if (process.platform === "win32") {              // Windows no ejecuta un programa sin ".exe"
        fs.copyFileSync(host, host + ".exe");
        host += ".exe";
    }
    execFileSync(host, [OUT, path.join(OUT, "screen.txt")], { stdio: "ignore" });
}

function sideBySide(file, a, b, c) {                 // referencia | Moine | RGB565 | diferencia x4; y sus cifras
    const S = 2, W = 240 * 4 * S + 3 * 8, H = 240 * S, img = Buffer.alloc(W * H * 3, 40);
    let n = 0, sum = 0, mx = 0, la = 0, lb = 0;
    for (let y = 0; y < 240; y++) for (let x = 0; x < 240; x++) {
        const i = (y * 240 + x) * 3;
        let d = 0;
        for (let k = 0; k < 3; k++) {
            d = Math.max(d, Math.abs(a[i + k] - b[i + k]));
            la += a[i + k];
            lb += b[i + k];
        }
        if (d > 16) n++;
        sum += d; mx = Math.max(mx, d);
        const put = (col, rgb) => {
            for (let sy = 0; sy < S; sy++) for (let sx = 0; sx < S; sx++) {
                const o = ((y * S + sy) * W + col * (240 * S + 8) + x * S + sx) * 3;
                img[o] = rgb[0]; img[o + 1] = rgb[1]; img[o + 2] = rgb[2];
            }
        };
        put(0, [a[i], a[i + 1], a[i + 2]]);
        put(1, [b[i], b[i + 1], b[i + 2]]);
        put(2, [c[i], c[i + 1], c[i + 2]]);
        const e = Math.min(255, d * 4);
        put(3, [e, e, e]);
    }
    png(file, W, H, img);
    return `${String(n).padStart(8)} (${(100 * n / 57600).toFixed(2)} %)        ${(sum / 57600).toFixed(2)}             ` +
        `${String(mx).padStart(3)}      ${(100 * lb / la).toFixed(1)} %`;
}

// las notas: [nombre, Materia, {fotograma: botones de la referencia}, fotograma de la captura]
const NOTE_NOTE = { 1: 50, 2: 65, 3: 80 };          // una nota de cada registro (core/internal.h SCENE_REG_*)
const NOTE_CASES = [
    ["cuerda_media_a", 0, { 5: ["2"] }, 8], ["cuerda_media_b", 0, { 5: ["2"] }, 20],
    ["cuerda_acorde", 10, { 5: ["1,2,3"] }, 14],
    ["placa_grave", 30, { 5: ["1"] }, 12], ["metal_aguda", 62.5, { 5: ["3"] }, 10],
    ["cristal_acorde_a", 100, { 5: ["1,2,3"] }, 12], ["cristal_acorde_b", 100, { 5: ["1,2,3"] }, 24],
    ["cristal_tres", 81, { 5: ["1"], 9: ["2"], 13: ["3"] }, 18],
];

function notes() {
    let script = "btn 9 1\nbtn 9 0\nbtn 5 1\nbtn 5 0\n";   // GLO: el theme rosa, el de la referencia
    for (const [name, m, clicks, cap] of NOTE_CASES) {
        script += `knob 0 ${m}\n` + KNOBS.map((v, k) => `knob ${k + 1} ${v}\n`).join("") + "scenereset\n";
        let f = 0;
        for (const k of Object.keys(clicks).map(Number).sort((x, y) => x - y)) {
            script += `frames ${k - f}\n`;
            f = k;
            for (const btn of clicks[k]) for (const n of btn.split(",")) script += `scenenote ${NOTE_NOTE[n]} 127\n`;
        }
        script += `frames ${cap - f}\nshot888 nota_${name}\nshot nota565_${name}\n`;
    }
    hostRun(script);
    console.log("caso                píxeles distintos (>16)   diferencia media   máxima   luz total Moine/ref");
    for (const [name, m, clicks, cap] of NOTE_CASES) {
        const a = reference(m, cap, clicks, `refnota_${name}.html`);
        const r = sideBySide(path.join(OUT, `nota_${name}.png`), a, ppm(path.join(OUT, `nota_${name}.ppm`)),
            ppm(path.join(OUT, `nota565_${name}.ppm`)));
        console.log(`${name.padEnd(18)} ${r}`);
    }
    console.log("imágenes: build/screen/nota_XX.png  (referencia | Moine | Moine en RGB565 | diferencia x4)");
}

// ORDEN 3, el marcador y los relojes: [tempo, swing, Materia, Golpe, Mano, Brasa]
const HUD_CASES = [
    [120, 75, 55, 80, 55, 20], [100, 0, 55, 80, 55, 20], [40, 5, 0, 0, 100, 50],
    [200, 33, 100, 100, 0, 0], [87, 68, 30, 25, 75, 90], [199, 11, 81, 50, 50, 50],
];

function hud() {
    let script = "btn 9 1\nbtn 9 0\nbtn 5 1\nbtn 5 0\n";   // GLO: el theme rosa, el de la referencia
    for (const [tp, sw, ...kn] of HUD_CASES) {
        // tempo y swing con las ruedas SELECT y ALGORITHM: primero al tope de abajo y luego hasta el valor
        script += `enc 0 -300\nenc 0 ${tp - 40}\nenc 1 -300\nenc 1 ${sw}\n` +
            kn.map((v, k) => `knob ${k} ${v}\n`).join("") +
            `scenereset\nframes ${FRAMES}\nexpect tempo ${tp}\nexpect swing ${sw}\nshot888 hud_${tp}_${sw}\nshot hud565_${tp}_${sw}\n`;
    }
    hostRun(script);
    console.log("tempo swing        píxeles distintos (>16)   diferencia media   máxima   luz total Moine/ref" +
        "     marcador          relojes");
    for (const [tp, sw, ...kn] of HUD_CASES) {
        const set = { "gr-tp": tp, "gr-sw": sw, "gr-1": kn[1], "gr-2": kn[2], "gr-3": kn[3] };
        const a = reference(kn[0], FRAMES, {}, `refhud_${tp}_${sw}.html`, set);
        const b = ppm(path.join(OUT, `hud_${tp}_${sw}.ppm`));
        fs.writeFileSync(path.join(OUT, `refhud_${tp}_${sw}.ppm`), Buffer.concat([Buffer.from("P6\n240 240\n255\n"), a]));
        const r = sideBySide(path.join(OUT, `hud_${tp}_${sw}.png`), a, b, ppm(path.join(OUT, `hud565_${tp}_${sw}.ppm`)));
        const zone = (x0, y0, x1, y1) => {           // píxeles distintos (>16) y diferencia máxima en un rectángulo
            let n = 0, mx = 0;
            for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) {
                const i = (y * 240 + x) * 3;
                let d = 0;
                for (let k = 0; k < 3; k++) d = Math.max(d, Math.abs(a[i + k] - b[i + k]));
                if (d > 16) n++;
                mx = Math.max(mx, d);
            }
            return `${String(n).padStart(3)} px (máx. ${String(mx).padStart(2)})`;
        };
        console.log(`${String(tp).padStart(5)} ${String(sw).padStart(5)}   ${r}     ${zone(0, 0, 80, 30)}     ${zone(0, 190, 240, 236)}`);
    }
    console.log("imágenes: build/screen/hud_TEMPO_SWING.png  (referencia | Moine | Moine en RGB565 | diferencia x4)");
}

function compare() {
    // el motor: un guion para port/host con lo mismo (Instrumento, ruedas, 25 fotogramas de 40 ms)
    let script = "btn 9 1\nbtn 9 0\nbtn 5 1\nbtn 5 0\n";   // GLO: el theme rosa, el de la referencia              // SEQ: Grid -> Instrumento
    for (const m of MATERIA) {
        const tag = String(m).replace(".", "_");
        script += `knob 0 ${m}\n` + KNOBS.map((v, k) => `knob ${k + 1} ${v}\n`).join("") +
            `scenereset\nframes ${FRAMES}\nshot888 moine_${tag}\nshot moine565_${tag}\n`;
    }
    fs.writeFileSync(path.join(OUT, "screen.txt"), script);
    let host = path.join(ROOT, "build", "host", "moine_host");
    if (process.platform === "win32") {              // Windows no ejecuta un programa sin ".exe"
        fs.copyFileSync(host, host + ".exe");
        host += ".exe";
    }
    execFileSync(host, [OUT, path.join(OUT, "screen.txt")], { stdio: "ignore" });
    console.log("Materia   píxeles distintos (>16)   diferencia media   máxima   luz total Moine/ref");
    for (const m of MATERIA) {
        const tag = String(m).replace(".", "_");
        const a = reference(m), b = ppm(path.join(OUT, `moine_${tag}.ppm`)), c = ppm(path.join(OUT, `moine565_${tag}.ppm`));
        fs.writeFileSync(path.join(OUT, `ref_${tag}.ppm`), Buffer.concat([Buffer.from("P6\n240 240\n255\n"), a]));
        const S = 2, W = 240 * 4 * S + 3 * 8, H = 240 * S, img = Buffer.alloc(W * H * 3, 40);
        let n = 0, sum = 0, mx = 0, la = 0, lb = 0;
        for (let y = 0; y < 240; y++) for (let x = 0; x < 240; x++) {
            const i = (y * 240 + x) * 3;
            let d = 0;
            for (let k = 0; k < 3; k++) {
                d = Math.max(d, Math.abs(a[i + k] - b[i + k]));
                la += a[i + k];
                lb += b[i + k];
            }
            if (d > 16) n++;
            sum += d; mx = Math.max(mx, d);
            const put = (col, rgb) => {
                for (let sy = 0; sy < S; sy++) for (let sx = 0; sx < S; sx++) {
                    const o = ((y * S + sy) * W + col * (240 * S + 8) + x * S + sx) * 3;
                    img[o] = rgb[0]; img[o + 1] = rgb[1]; img[o + 2] = rgb[2];
                }
            };
            put(0, [a[i], a[i + 1], a[i + 2]]);
            put(1, [b[i], b[i + 1], b[i + 2]]);
            put(2, [c[i], c[i + 1], c[i + 2]]);
            const e = Math.min(255, d * 4);
            put(3, [e, e, e]);
        }
        png(path.join(OUT, `materia_${tag}.png`), W, H, img);
        console.log(`${String(m).padStart(5)} %   ${String(n).padStart(8)} (${(100 * n / 57600).toFixed(2)} %)` +
            `        ${(sum / 57600).toFixed(2)}             ${String(mx).padStart(3)}      ${(100 * lb / la).toFixed(1)} %`);
    }
    console.log("imágenes: build/screen/materia_XX.png  (referencia | Moine | Moine en RGB565 | diferencia x4)");
}

if (!CHROME) throw new Error("no encuentro Chrome: pon su ruta en CHROME");
if (process.argv[2] === "font") font();
else if (process.argv[2] === "words") words();
else if (process.argv[2] === "letters") letters();
else if (process.argv[2] === "splash") splash();
else if (process.argv[2] === "compare") compare();
else if (process.argv[2] === "notes") notes();
else if (process.argv[2] === "hud") hud();
else console.log("uso: node tools/screen_ref.mjs font | words | letters | splash | compare | notes | hud");
