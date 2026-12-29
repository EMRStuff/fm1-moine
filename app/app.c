/* Moine en el FM-1 (fm1-base). El firmware entero es el motor de ../core; este archivo solo pasa el
 * panel hacia dentro, y el sonido, las luces y la pantalla hacia fuera. */
#include "app.h"
#include "../core/moine.h"

/* ---- la pantalla: el motor la dibuja por franjas en RGB565 --------------------------------------- */
#define BAND_ROWS 20
#define NBANDS (240 / BAND_ROWS)
/* dos, por turnos: lcd_blit deja la franja enviándose sola y vuelve; mientras sale no se puede tocar su memoria */
static uint16_t band_mem[2][240 * BAND_ROWS] PLAT_POOL __attribute__((aligned(4)));
static uint32_t band_turn;
static uint32_t lcd_ticks, lcd_frames;               /* lo que ha gastado la pantalla, sin contar el audio que la interrumpe */
static volatile uint32_t audio_ticks;                /* ni la espera a que salga la franja anterior */
static uint32_t band_sum[NBANDS];                    /* lo que se envió en cada franja (para no repetirla) */

static void screen_send(void)                        /* solo las franjas que cambiaron de verdad */
{
    uint32_t y;
    int y0, y1;
    moine_dirty_rows(&y0, &y1);
    if (y1 < y0)
        return;
    for (y = (uint32_t)y0 / BAND_ROWS * BAND_ROWS; y <= (uint32_t)y1 && y < 240u; y += BAND_ROWS) {
        uint16_t *band = band_mem[band_turn];        /* la que no se está enviando */
        uint32_t h = moine_band_lcd((int)y, band);   /* el resumen de la franja */
        if (h == band_sum[y / BAND_ROWS])
            continue;                                /* igual que la que ya está en pantalla */
        band_sum[y / BAND_ROWS] = h;
        {
            uint32_t t0 = plat_ticks24(), a0 = audio_ticks;
            lcd_blit(0, y, 240, BAND_ROWS, band);   /* espera a que salga la anterior, y deja esta saliendo */
            lcd_ticks -= plat_ticks24() - t0 - (audio_ticks - a0);
        }
        band_turn ^= 1u;
    }
}

/* ---- el panel y el MIDI --------------------------------------------------------------------------- */
static uint32_t keys_was, btn_was;

static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), k, pkt;
    int port;
    for (k = 0; k < NKEYS; k++)
        if ((keys ^ keys_was) >> k & 1u)
            moine_key((int)k, (int)(keys >> k & 1u), 100);
    for (k = 0; k < NB; k++)
        if ((btn ^ btn_was) >> k & 1u)
            moine_button((int)k, (int)(btn >> k & 1u));   /* B_* y MOINE_BTN_* van en el mismo orden */
    for (k = 0; k < NE; k++) {
        int32_t d = plat_enc((int)k);                     /* EN_* y MOINE_ENC_* también */
        if (d)
            moine_encoder((int)k, (int)d);
    }
    moine_master(plat_master());                          /* para enseñarlo en pantalla al girarla */
    keys_was = keys;
    btn_was = btn;
    while (plat_midi_in(&pkt, &port))                     /* USB y el jack TRS */
        moine_midi((uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16 & 0x7Fu), (uint8_t)(pkt >> 24 & 0x7Fu));
}

/* ---- las llamadas de fm1-base ---------------------------------------------------------------------- */
/* SAVE (DISENO.md 1): un solo hueco, OBJ_STATE (app.h). Al encender, lo de partida y encima lo guardado, si lo hay y
 * vale (moine_load lo comprueba: si no, se queda lo de partida) */
static uint8_t save_buf[MOINE_SAVE_BYTES];

static uint8_t theme_buf;                            /* OBJ_THEME */

void app_splash(void)                                /* lo primero al encender, antes de app_init */
{
    if (plat_store_load(OBJ_THEME, &theme_buf, 1u) == 1)
        moine_theme_set(theme_buf);                   /* ya con el color guardado: sin destello azul */
    moine_splash();
    screen_send();
}

void app_init(void)
{
    int n;
    moine_init(44100);
    n = plat_store_load(OBJ_STATE, save_buf, sizeof save_buf);
    if (n > 0)
        moine_load(save_buf, (uint32_t)n);
    if (plat_store_load(OBJ_THEME, &theme_buf, 1u) == 1)
        moine_theme_set(theme_buf);                   /* (si no vale, se queda el azul) */
}

static void save_if_asked(void)                      /* SAVE pulsado: lo guarda fm1-base (dos copias: un corte de */
{                                                    /* corriente a medias deja la anterior), y "SAVED" si salió bien */
    uint32_t n;
    if (!moine_save_pending())
        return;
    n = moine_save_get(save_buf);
    moine_saved(plat_store_save(OBJ_STATE, save_buf, n) == 0);
}

static void save_theme(void)                         /* el theme de GLO, solo: al dejar de tocarlo */
{
    int t = moine_theme_pending();
    if (t < 0)
        return;
    theme_buf = (uint8_t)t;
    (void)plat_store_save(OBJ_THEME, &theme_buf, 1u);
}

/* ---- la CPU del audio: cuánto del tiempo de cada bloque se gasta en calcularlo ------------------ */
static volatile uint32_t cpu_sum, cpu_max, cpu_blocks;   /* décimas de %; el audio escribe, el bucle lee */

static void cpu_report(void)                         /* cada medio segundo, al motor (modo depuración) */
{
    static uint32_t since;
    uint32_t f, sum, mx, nb, ms = plat_ms() - since;
    if (ms < 500u)
        return;
    since = plat_ms();
    f = plat_lock();                                  /* que el audio no escriba a medias */
    sum = cpu_sum; mx = cpu_max; nb = cpu_blocks;
    cpu_sum = cpu_max = cpu_blocks = 0;
    plat_unlock(f);
    if (nb)
        moine_cpu((int)(sum / nb), (int)mx);
    moine_lcd((int)(lcd_ticks / PLAT_TICKS_PER_US / 10u / ms), (int)((lcd_frames * 1000u + ms / 2u) / ms));   /* us / (ms * 1000) * 100 */
    lcd_ticks = lcd_frames = 0;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t t0 = plat_ticks24(), us, pct;
    moine_render(lr, n, master_q12);                  /* el volumen de MASTER (APP_GAIN), el motor lo suaviza */
    t0 = plat_ticks24() - t0;
    audio_ticks += t0;
    us = t0 / PLAT_TICKS_PER_US;
    pct = us * 441u / (n * 10u) ;                    /* décimas de %: us / (n / 44100 s) * 1000 */
    cpu_sum += pct;
    cpu_blocks++;
    if (pct > cpu_max)
        cpu_max = pct;
}

void app_panic(void) { moine_panic(); }

void app_ui_init(void)                               /* sigue la pantalla de entrada (moine_frame la mueve), pero */
{                                                    /* entre medias la base puede haber dibujado: se envía entera */
    uint32_t i;
    for (i = 0; i < NBANDS; i++)
        band_sum[i] = 0;
}

void app_frame(void)
{
    input();
    cpu_report();
    save_if_asked();
    save_theme();
    moine_battery(plat_battery());                    /* 0..3; 4 = enchufado por USB, -1 sin leer: el tridente USB */
    {
        uint32_t t0 = plat_ticks24(), a0 = audio_ticks;
        if (moine_frame(plat_ms())) {
            screen_send();
            lcd_frames++;
        }
        lcd_ticks += plat_ticks24() - t0 - (audio_ticks - a0);
    }
    plat_glow(1);                                     /* los botones apagados brillan un poco: se ven a oscuras */
    plat_leds(moine_button_leds(), moine_key_leds());
    plat_lights_mid(0u, moine_key_dim());             /* las tenues (~12 % de luz: al ojo, cerca de un tercio) */
}

void app_input_only(void) { input(); }

void app_say(const char *a, const char *b)
{
    (void)b;
    moine_toast(a);
}

#ifdef PLAT_HOST
#include <stdlib.h>
#include <string.h>
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "debug")) *got = moine_debug();
    else if (!strcmp(what, "volume")) *got = moine_volume();
    else if (!strcmp(what, "octave")) *got = moine_octave();
    else if (!strcmp(what, "mode")) *got = moine_mode();
    else if (!strcmp(what, "theme")) *got = moine_theme();
    else if (!strcmp(what, "splash")) *got = moine_splash_now();
    else if (!strcmp(what, "saved")) *got = moine_saved_now();
    else if (!strcmp(what, "rec")) *got = moine_rec();
    else if (!strcmp(what, "ask")) *got = moine_asking();
    else if (!strcmp(what, "metro")) *got = moine_metro();
    else if (!strcmp(what, "page")) *got = moine_page();
    else if (!strcmp(what, "drumsel")) *got = moine_drum_sel();
    else if (!strncmp(what, "drumstep", 8)) *got = moine_drum_step(atoi(what + 8));
    else if (!strncmp(what, "drumknob", 8)) *got = moine_drum_knob(atoi(what + 8));
    else if (!strncmp(what, "fx", 2)) *got = moine_fx(atoi(what + 2));
    else if (!strncmp(what, "lfo", 3)) *got = moine_lfo(atoi(what + 3));
    else if (!strcmp(what, "follow")) *got = moine_follow();
    else if (!strcmp(what, "cursor")) *got = moine_cursor();
    else if (!strcmp(what, "length")) *got = moine_length();
    else if (!strcmp(what, "tempo")) *got = moine_tempo();
    else if (!strcmp(what, "swing")) *got = moine_swing();
    else if (!strcmp(what, "playing")) *got = moine_playing();
    else if (!strcmp(what, "head")) *got = moine_head();
    else if (!strcmp(what, "voices")) *got = moine_voices_active();
    else if (!strncmp(what, "knob", 4)) *got = moine_knob(atoi(what + 4));
    else if (!strncmp(what, "notes", 5)) *got = moine_step_notes(atoi(what + 5));
    else return 0;
    return 1;
}
#endif
