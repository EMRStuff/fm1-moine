/* Moine en el FM-1 (fm1-base). El firmware entero es el motor de ../core; este archivo solo pasa el
 * panel hacia dentro, y el sonido, las luces y la pantalla hacia fuera. */
#include "app.h"
#include "../core/moine.h"

/* ---- la pantalla: índices de color -> RGB565 por franjas ---------------------------------------- */
#define BAND_ROWS 20
static uint16_t band[240 * BAND_ROWS] PLAT_POOL;
static uint16_t pal_be[16];                          /* la paleta como la quiere la pantalla: bytes al revés */

static void screen_send(void)
{
    const uint8_t *src = moine_framebuffer();
    const uint16_t *pal = moine_palette();
    uint32_t i, y;
    for (i = 0; i < 16u; i++)
        pal_be[i] = (uint16_t)((pal[i] >> 8) | (pal[i] << 8));
    for (y = 0; y < 240u; y += BAND_ROWS) {
        for (i = 0; i < 240u * BAND_ROWS; i++)
            band[i] = pal_be[src[i] & 15u];
        src += 240u * BAND_ROWS;
        lcd_blit(0, y, 240, BAND_ROWS, band);       /* (espera a que la franja anterior haya salido) */
    }
}

/* ---- el panel y el MIDI --------------------------------------------------------------------------- */
static uint32_t keys_was, btn_was;

static void save_now(void)
{
    uint32_t size;
    const void *p = moine_state(&size);
    if (plat_store_save(OBJ_STATE, p, size) == 0) {
        moine_state_saved();
        moine_toast("GUARDADO");
    } else
        moine_toast("NO SE GUARDO");
}

static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), k, pkt;
    int port;
    for (k = 0; k < NKEYS; k++)
        if ((keys ^ keys_was) >> k & 1u)
            moine_key((int)k, (int)(keys >> k & 1u), 100);
    for (k = 0; k < NB; k++)
        if ((btn ^ btn_was) >> k & 1u) {
            moine_button((int)k, (int)(btn >> k & 1u));   /* B_* y MOINE_BTN_* van en el mismo orden */
            if (k == B_SAVE && (btn >> k & 1u))
                save_now();
        }
    for (k = 0; k < NE; k++) {
        int32_t d = plat_enc((int)k);                     /* EN_* y MOINE_ENC_* también */
        if (d)
            moine_encoder((int)k, (int)d);
    }
    keys_was = keys;
    btn_was = btn;
    while (plat_midi_in(&pkt, &port))                     /* USB y el jack TRS */
        moine_midi((uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16 & 0x7Fu), (uint8_t)(pkt >> 24 & 0x7Fu));
}

/* ---- las llamadas de fm1-base ---------------------------------------------------------------------- */
void app_init(void)
{
    static uint32_t blob[PLAT_STORE_MAX / 4];
    int n;
    moine_init(44100);
    n = plat_store_load(OBJ_STATE, blob, sizeof blob);
    if (n > 0)
        moine_state_load(blob, (uint32_t)n);         /* rechazado si no es de esta versión: los de fábrica */
}

/* ---- la CPU del audio: cuánto del tiempo de cada bloque se gasta en calcularlo ------------------ */
static volatile uint32_t cpu_sum, cpu_max, cpu_blocks;   /* décimas de %; el audio escribe, el bucle lee */

static void cpu_report(void)                         /* cada medio segundo, al motor (modo depuración) */
{
    static uint32_t since;
    uint32_t f, sum, mx, nb;
    if (plat_ms() - since < 500u)
        return;
    since = plat_ms();
    f = plat_lock();                                  /* que el audio no escriba a medias */
    sum = cpu_sum; mx = cpu_max; nb = cpu_blocks;
    cpu_sum = cpu_max = cpu_blocks = 0;
    plat_unlock(f);
    if (nb)
        moine_cpu((int)(sum / nb), (int)mx);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float gain_now;
    float gain = (float)master_q12 * (1.0f / 4096.0f);
    uint32_t i, t0 = plat_ticks24(), us, pct;
    moine_render(lr, n);
    for (i = 0; i < n; i++) {
        gain_now += (gain - gain_now) * 0.004f;      /* ~5 ms: girar MASTER no hace clic */
        lr[2 * i] = (int32_t)((float)lr[2 * i] * gain_now);
        lr[2 * i + 1] = (int32_t)((float)lr[2 * i + 1] * gain_now);
    }
    us = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
    pct = us * 441u / (n * 10u) ;                    /* décimas de %: us / (n / 44100 s) * 1000 */
    cpu_sum += pct;
    cpu_blocks++;
    if (pct > cpu_max)
        cpu_max = pct;
}

void app_panic(void) { moine_panic(); }

void app_ui_init(void) { lcd_fill(0, 0, 240, 240, 0); }

void app_frame(void)
{
    input();
    cpu_report();
    if (moine_frame(plat_ms()))
        screen_send();
    plat_glow(1);                                     /* los botones apagados brillan un poco: se ven a oscuras */
    plat_leds(moine_button_leds(), moine_key_leds());
}

void app_input_only(void) { input(); }

void app_say(const char *a, const char *b)
{
    (void)b;
    moine_toast(a);
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "preset")) *got = moine_preset();
    else if (!strcmp(what, "octave")) *got = moine_octave();
    else if (!strcmp(what, "ratio")) *got = moine_ratio();
    else if (!strcmp(what, "voices")) *got = moine_voices_active();
    else if (!strcmp(what, "dirty")) *got = moine_state_dirty();
    else if (!strcmp(what, "debug")) *got = moine_debug();
    else return 0;
    return 1;
}
#endif
