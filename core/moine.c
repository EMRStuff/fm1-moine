/* Moine: el panel y los ajustes. Traduce teclas, botones, ruedas y MIDI en notas y ajustes. */
#include "internal.h"

#define SET_MAGIC 0x4D4F4931u                        /* "MOI1": otro número carga los de fábrica */

moine_set_t g_set;
const char *const KNOB_NAME[MOINE_NKNOBS] = {"BRILLO", "CAIDA", "ATAQUE", "SOLTAR"};

/* los presets: nombre, razón (ALGO) y las cuatro ruedas */
typedef struct { const char *name; int8_t ratio; uint8_t knob[MOINE_NKNOBS]; } preset_t;
static const preset_t PRESET[] = {
    {"CAMPANA", 5, {100, 75, 0, 105}},
    {"PIANO E", 1, {70, 45, 0, 60}},
    {"BAJO", 0, {85, 30, 0, 25}},
    {"PAD", 3, {50, 127, 95, 110}},
    {"METAL", 7, {110, 60, 10, 80}},
};
#define NPRESETS ((int)(sizeof PRESET / sizeof PRESET[0]))

static int dirty;
static uint32_t keys_held, btn_held;
static int8_t key_note[MOINE_NKEYS];                 /* la nota que sonó al pulsar cada tecla */
static uint32_t now_ms;

int g_last_knob = -1;
uint32_t g_last_knob_ms;
char g_toast[20];
uint32_t g_toast_until;

void moine_toast(const char *text)
{
    int i;
    for (i = 0; i < (int)sizeof g_toast - 1 && text && text[i]; i++)
        g_toast[i] = text[i];
    g_toast[i] = 0;
    g_toast_until = now_ms + 1200u;
}

static void preset_load(int p)
{
    int k;
    p = (p % NPRESETS + NPRESETS) % NPRESETS;
    g_set.preset = (int8_t)p;
    g_set.ratio = PRESET[p].ratio;
    for (k = 0; k < MOINE_NKNOBS; k++)
        g_set.knob[k] = PRESET[p].knob[k];
    dirty = 1;
}

static void defaults(void)
{
    g_set.magic = SET_MAGIC;
    g_set.octave = 0;
    g_set.rsv = 0;
    preset_load(0);
    dirty = 0;
}

void moine_init(uint32_t sample_rate)
{
    int k;
    synth_init(sample_rate);
    defaults();
    keys_held = btn_held = 0;
    for (k = 0; k < MOINE_NKEYS; k++)
        key_note[k] = -1;
    g_toast[0] = 0;
    g_toast_until = 0;
    g_last_knob = -1;
    ui_init();
}

/* ---- el panel --------------------------------------------------------------------------------- */
void moine_key(int key, int down, int velocity)
{
    uint32_t bit;
    if (key < 0 || key >= MOINE_NKEYS)
        return;
    bit = 1u << key;
    if (down && !(keys_held & bit)) {
        int note = 53 + key + 12 * g_set.octave;     /* tecla 0 = F3 = MIDI 53 */
        key_note[key] = (int8_t)note;
        keys_held |= bit;
        synth_note_on(note, velocity);
    } else if (!down && (keys_held & bit)) {
        keys_held &= ~bit;
        if (key_note[key] >= 0)
            synth_note_off(key_note[key]);           /* la de cuando se pulsó, aunque cambie la octava */
        key_note[key] = -1;
    }
}

static void octave_step(int d)
{
    int o = g_set.octave + d;
    char t[12] = "OCTAVA +0";
    if (o < -2 || o > 2)
        return;
    g_set.octave = (int8_t)o;
    dirty = 1;
    t[7] = o < 0 ? '-' : '+';
    t[8] = (char)('0' + (o < 0 ? -o : o));
    moine_toast(t);
}

void moine_button(int btn, int down)
{
    uint32_t bit;
    if (btn < 0 || btn >= MOINE_NBTN)
        return;
    bit = 1u << btn;
    if (down)
        btn_held |= bit;
    else
        btn_held &= ~bit;
    if (!down)
        return;
    if (btn == MOINE_BTN_OCTDN)
        octave_step(-1);
    else if (btn == MOINE_BTN_OCTUP)
        octave_step(1);
    else if (btn == MOINE_BTN_HOME && (btn_held >> MOINE_BTN_SEL & 1u)) {
        g_debug = !g_debug;                          /* SEL + HOME: el modo de depuración */
        moine_toast(g_debug ? "DEPURAR SI" : "DEPURAR NO");
    } else if (btn == MOINE_BTN_HOME)
        moine_panic();
}

int g_debug, g_cpu_avg = -1, g_cpu_max = -1;
int moine_debug(void) { return g_debug; }
void moine_cpu(int avg_tenths, int max_tenths)
{
    g_cpu_avg = avg_tenths;
    g_cpu_max = max_tenths;
}

void moine_encoder(int enc, int d)
{
    if (!d)
        return;
    if (enc == MOINE_ENC_PRESET) {
        preset_load(g_set.preset + d);               /* da la vuelta: del último al primero */
        moine_toast(PRESET[g_set.preset].name);
    } else if (enc == MOINE_ENC_ALGO) {
        int r = g_set.ratio + d;
        char t[20] = "RAZON ";
        int i = 6;
        const char *s;
        r = r < 0 ? 0 : r >= NRATIOS ? NRATIOS - 1 : r;   /* con tope en los extremos */
        if (r == g_set.ratio)
            return;
        g_set.ratio = (int8_t)r;
        dirty = 1;
        for (s = RATIO_NAME[r]; *s; s++)
            t[i++] = *s;
        t[i] = 0;
        moine_toast(t);
    } else if (enc >= MOINE_ENC_K1 && enc <= MOINE_ENC_K4) {
        int k = enc - MOINE_ENC_K1, x = g_set.knob[k] + 3 * d;
        g_set.knob[k] = (uint8_t)(x < 0 ? 0 : x > 127 ? 127 : x);
        g_last_knob = k;
        g_last_knob_ms = now_ms;
        dirty = 1;
    }
}

void moine_midi(uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t type = st & 0xF0u;
    if (type == 0x90u && d2)
        synth_note_on(d1, d2);
    else if (type == 0x80u || type == 0x90u)
        synth_note_off(d1);
    else if (type == 0xB0u && d1 >= 20 && d1 <= 23) {
        g_set.knob[d1 - 20] = (uint8_t)(d2 & 127);
        g_last_knob = d1 - 20;
        g_last_knob_ms = now_ms;
        dirty = 1;
    } else if (type == 0xB0u && d1 == 123)
        moine_panic();
}

void moine_panic(void) { synth_all_off(); }

/* ---- el audio y la pantalla ------------------------------------------------------------------- */
void moine_render(int32_t *lr, uint32_t n) { synth_render(lr, n); }

int moine_frame(uint32_t ms)
{
    static uint32_t last_draw;
    now_ms = ms;
    if (g_toast_until && ms >= g_toast_until)
        g_toast_until = 0;
    /* a unos 30 dibujos por segundo: la pantalla del FM-1 tarda 21 ms en recibir una entera */
    if (ms - last_draw < 33u && last_draw)
        return 0;
    last_draw = ms ? ms : 1u;
    ui_draw(ms);
    return 1;
}

uint32_t moine_key_leds(void) { return keys_held; }

uint32_t moine_button_leds(void)
{
    uint32_t b = btn_held;
    if (g_set.octave < 0) b |= 1u << MOINE_BTN_OCTDN;
    if (g_set.octave > 0) b |= 1u << MOINE_BTN_OCTUP;
    if (dirty) b |= 1u << MOINE_BTN_SAVE;            /* SAVE encendido: hay cambios sin guardar */
    return b;
}

/* ---- guardar ---------------------------------------------------------------------------------- */
const void *moine_state(uint32_t *size)
{
    *size = (uint32_t)sizeof g_set;
    return &g_set;
}

int moine_state_load(const void *blob, uint32_t size)
{
    const moine_set_t *s = (const moine_set_t *)blob;
    int k;
    if (size != sizeof g_set || s->magic != SET_MAGIC || s->preset < 0 || s->preset >= NPRESETS ||
        s->ratio < 0 || s->ratio >= NRATIOS || s->octave < -2 || s->octave > 2)
        return -1;
    for (k = 0; k < MOINE_NKNOBS; k++)
        if (s->knob[k] > 127)
            return -1;
    g_set = *s;
    dirty = 0;
    return 0;
}

int moine_state_dirty(void) { return dirty; }
void moine_state_saved(void) { dirty = 0; }

/* ---- para pruebas ----------------------------------------------------------------------------- */
int moine_preset(void) { return g_set.preset; }
int moine_ratio(void) { return g_set.ratio; }
int moine_knob(int k) { return k >= 0 && k < MOINE_NKNOBS ? g_set.knob[k] : -1; }
int moine_octave(void) { return g_set.octave; }
int moine_voices_active(void) { return synth_voices_active(); }
const char *moine_preset_name(int p) { return p >= 0 && p < NPRESETS ? PRESET[p].name : ""; }
const char *moine_toast_now(void) { return g_toast_until ? g_toast : ""; }
