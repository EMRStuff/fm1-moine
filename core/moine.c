/* Moine: el panel y el audio. Paso 3: las teclas golpean una voz de madera (voice.c, el resonador de
 * Rings); Octava - y + mueven el teclado; MASTER es el volumen; SEL + HOME, el modo de depuración.
 * Lo que hará cada tecla, botón y rueda lo decide docs/DISENO.md. */
#include "internal.h"

static uint32_t btn_held;
static int octave;                                   /* -2..+2 (DISENO.md: 2 octavas abajo y 2 arriba) */
#define NOTE_F3 53                                   /* la primera tecla del FM-1 */
static uint32_t now_ms;
static int redraw;                                   /* hay que volver a dibujar la pantalla */

char g_toast[20];
uint32_t g_toast_until;
int g_debug, g_cpu_avg = -1, g_cpu_max = -1;

void moine_toast(const char *text)
{
    int i;
    for (i = 0; i < (int)sizeof g_toast - 1 && text && text[i]; i++)
        g_toast[i] = text[i];
    g_toast[i] = 0;
    g_toast_until = (now_ms + 1200u) | 1u;           /* (nunca 0: 0 es "no hay mensaje") */
    redraw = 1;
}

/* ---- MASTER: el volumen -----------------------------------------------------------------------
 * El port lo aplica (en el FM-1, fm1-base pasa el volumen a app_render); el motor solo lo enseña en
 * pantalla al moverse. La rueda tiembla un poco: un cambio de menos de ~1 % no cuenta. */
#define MASTER_STEP 40u
static uint32_t master_pos;
static int master_known, volume;

static void num_cat(char *t, int v)                  /* añade v (0..999) al final de t, sin libc */
{
    char r[4];
    int n = 0, i = 0;
    while (t[i])
        i++;
    do r[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 3);
    while (n)
        t[i++] = r[--n];
    t[i] = 0;
}

void moine_master(uint32_t pos)
{
    uint32_t d;
    int v;
    char t[16] = "VOLUMEN ";
    if (pos > MOINE_MASTER_MAX)
        pos = MOINE_MASTER_MAX;
    d = pos > master_pos ? pos - master_pos : master_pos - pos;
    if (master_known && d < MASTER_STEP && pos != 0u && pos != MOINE_MASTER_MAX)
        return;
    master_pos = pos;
    v = (int)((pos * 100u + MOINE_MASTER_MAX / 2u) / MOINE_MASTER_MAX);
    if (!master_known) {                             /* la primera lectura, al encender: sin mensaje */
        master_known = 1;
        volume = v;
        return;
    }
    if (v == volume)
        return;
    volume = v;
    num_cat(t, v);
    moine_toast(t);
}

uint32_t moine_gain_q12(uint32_t pos)                /* la curva de fm1-base (APP_GAIN): el cuadrado */
{
    if (pos > MOINE_MASTER_MAX)
        pos = MOINE_MASTER_MAX;
    return pos * pos >> 12;
}

int moine_volume(void) { return volume; }

/* ---- el panel --------------------------------------------------------------------------------- */
void moine_init(uint32_t sample_rate)
{
    voice_init(sample_rate);
    btn_held = 0;
    octave = 0;
    now_ms = 0;
    g_toast[0] = 0;
    g_toast_until = 0;
    master_known = 0;
    volume = 0;
    redraw = 1;
    ui_init();
}

void moine_key(int key, int down, int velocity)
{
    (void)velocity;                                  /* las teclas del FM-1 no tienen fuerza (DISENO.md) */
    if (key < 0 || key >= MOINE_NKEYS || !down)
        return;                                      /* soltar no hace nada: el golpe suena hasta apagarse */
    voice_strike(NOTE_F3 + key + 12 * octave);
}

void moine_button(int btn, int down)
{
    if (btn < 0 || btn >= MOINE_NBTN)
        return;
    if (!down) {
        btn_held &= ~(1u << btn);
        return;
    }
    btn_held |= 1u << btn;
    if (btn == MOINE_BTN_HOME && (btn_held >> MOINE_BTN_SEL & 1u)) {
        g_debug = !g_debug;                          /* SEL + HOME: el modo de depuración */
        moine_toast(g_debug ? "DEPURAR SI" : "DEPURAR NO");
    } else if (btn == MOINE_BTN_OCTDN && octave > -2)
        octave--;
    else if (btn == MOINE_BTN_OCTUP && octave < 2)
        octave++;
}

void moine_encoder(int enc, int detents) { (void)enc; (void)detents; }

void moine_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
    if ((status & 0xF0u) == 0x90u && d2 > 0u)        /* nota de cualquier canal (la fuerza, más adelante) */
        voice_strike(d1 & 0x7F);
}

void moine_panic(void) { voice_silence(); }

int moine_octave(void) { return octave; }

int moine_debug(void) { return g_debug; }

void moine_cpu(int avg_tenths, int max_tenths)
{
    if (avg_tenths != g_cpu_avg || max_tenths != g_cpu_max)
        redraw |= g_debug;
    g_cpu_avg = avg_tenths;
    g_cpu_max = max_tenths;
}

/* ---- el audio: la voz, con el volumen (suavizado, ~5 ms), a 24 bits ---------------------------- */
#define CHUNK 256u
static float gain_now, mono[CHUNK], work[CHUNK];

void moine_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    float gain = (float)gain_q12 * (1.0f / 4096.0f);
    while (n) {
        uint32_t m = n < CHUNK ? n : CHUNK, i;
        voice_render(mono, work, m);
        for (i = 0; i < m; i++) {
            float s;
            gain_now += (gain - gain_now) * 0.004f;
            s = mono[i] * gain_now;
            if (s > 1.0f) s = 1.0f;                  /* (por si acaso: nunca más de 0 dB) */
            if (s < -1.0f) s = -1.0f;
            lr[2 * i] = lr[2 * i + 1] = (int32_t)(s * 8388607.0f);
        }
        lr += 2u * m;
        n -= m;
    }
}

/* ---- la pantalla: solo se dibuja cuando algo cambió ------------------------------------------- */
int moine_frame(uint32_t ms)
{
    now_ms = ms;
    if (g_toast_until && (int32_t)(ms - g_toast_until) >= 0) {
        g_toast_until = 0;
        redraw = 1;
    }
    if (!redraw)
        return 0;
    redraw = 0;
    ui_draw(ms);
    return 1;
}

uint32_t moine_key_leds(void) { return 0; }
uint32_t moine_button_leds(void) { return 0; }
const char *moine_toast_now(void) { return g_toast_until ? g_toast : ""; }
