/* Moine, port web: el motor compilado a WebAssembly con Emscripten (tools/build_web.sh).
 * El navegador llama a las funciones moine_* directamente y a estas dos, que pasan el sonido y la pantalla
 * a los formatos de la web. Corre dentro de un AudioWorklet (port/web/worklet.js): el audio manda. */
#include "../../core/moine.h"

#define MAXN 256
static int32_t lr[MAXN * 2];
static float out[MAXN * 2];                          /* L (n valores) y después R (n valores) */
static uint8_t rgba[MOINE_W * MOINE_H * 4];
static uint32_t gain = 2621;                         /* MASTER al 80 % (la página lo manda al arrancar) */

#define EXPORT __attribute__((used, visibility("default")))

EXPORT void web_master(int pos)                      /* la rueda MASTER de la página, 0..4096 */
{
    moine_master((uint32_t)pos);
    gain = moine_gain_q12((uint32_t)pos);
}

EXPORT float *web_render(int n)                      /* n <= 256 frames; devuelve L y R seguidos */
{
    int i;
    if (n > MAXN) n = MAXN;
    moine_render(lr, (uint32_t)n, gain);
    for (i = 0; i < n; i++) {
        out[i] = (float)lr[2 * i] * (1.0f / 8388608.0f);
        out[n + i] = (float)lr[2 * i + 1] * (1.0f / 8388608.0f);
    }
    return out;
}

/* SAVE (DISENO.md 1): en la web, lo guardado va al almacenamiento del navegador (la página, localStorage) */
static uint8_t save_buf[MOINE_SAVE_BYTES];
EXPORT uint8_t *web_save_buf(void) { return save_buf; }
EXPORT int web_save_take(void)                       /* SAVE pulsado: los bytes en web_save_buf; si no, 0 */
{
    return moine_save_pending() ? (int)moine_save_get(save_buf) : 0;
}
EXPORT int web_load(int n) { return moine_load(save_buf, (uint32_t)n); }   /* al encender: lo de web_save_buf */
/* el theme (GLO) se guarda solo: la página, aparte de SAVE. La de entrada sale al arrancar */
EXPORT int web_theme_take(void) { return moine_theme_pending(); }
EXPORT void web_boot(int theme) { moine_theme_set(theme); moine_splash(); }
EXPORT void web_saved(int ok) { moine_saved(ok); }

EXPORT uint8_t *web_rgba(void)                       /* la pantalla, 240 x 240 RGBA para un canvas: los */
{                                                    /* colores que verá el FM-1 (RGB565), como en el aparato */
    static uint16_t px[MOINE_W * MOINE_H];
    int i;
    moine_band(0, MOINE_H, px);
    for (i = 0; i < MOINE_W * MOINE_H; i++) {
        uint32_t c = px[i];
        rgba[4 * i] = (uint8_t)((((c >> 11) & 31u) * 255u + 15u) / 31u);
        rgba[4 * i + 1] = (uint8_t)((((c >> 5) & 63u) * 255u + 31u) / 63u);
        rgba[4 * i + 2] = (uint8_t)(((c & 31u) * 255u + 15u) / 31u);
        rgba[4 * i + 3] = 255;
    }
    return rgba;
}
