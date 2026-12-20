/* Moine: el panel y el audio. Esqueleto vacío (paso 2): todavía no hay sonido; solo el volumen MASTER,
 * los mensajes en pantalla y el modo de depuración. Lo que hará cada tecla, botón y rueda lo decide
 * docs/DISENO.md y llega en los pasos siguientes. */
#include "internal.h"

static uint32_t btn_held;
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
    (void)sample_rate;
    btn_held = 0;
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
    (void)key; (void)down; (void)velocity;           /* sin sonido todavía */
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
    }
}

void moine_encoder(int enc, int detents) { (void)enc; (void)detents; }

void moine_midi(uint8_t status, uint8_t d1, uint8_t d2) { (void)status; (void)d1; (void)d2; }

void moine_panic(void) {}

int moine_debug(void) { return g_debug; }

void moine_cpu(int avg_tenths, int max_tenths)
{
    if (avg_tenths != g_cpu_avg || max_tenths != g_cpu_max)
        redraw |= g_debug;
    g_cpu_avg = avg_tenths;
    g_cpu_max = max_tenths;
}

/* ---- el audio ---------------------------------------------------------------------------------
 * Todavía no hay sonido: silencio, con el volumen ya puesto en su sitio (suavizado, ~5 ms) para cuando lo haya. */
static float gain_now;

void moine_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    float gain = (float)gain_q12 * (1.0f / 4096.0f), s = 0.0f;
    uint32_t i;
    for (i = 0; i < n; i++) {
        gain_now += (gain - gain_now) * 0.004f;
        lr[2 * i] = (int32_t)(s * gain_now);
        lr[2 * i + 1] = (int32_t)(s * gain_now);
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
