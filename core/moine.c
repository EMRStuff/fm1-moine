/* Moine: el panel, el patrón y el audio (docs/DISENO.md 3, 4, 5 y 6; v1.5: JAM y SEQ, una sola pantalla).
 *
 * Dos lados: el bucle principal (teclas, botones, ruedas, MIDI, pantalla) y el audio (moine_render).
 * El bucle escribe el patrón y los mandos (internal.h); las notas que tocas en directo le llegan al audio
 * por una cola. El audio lleva el reloj del patrón, golpea las voces y dice qué paso suena (g_head). */
#include "internal.h"

/* ---- lo compartido ------------------------------------------------------------------------------ */
volatile uint32_t g_step[SEQ_STEPS];
volatile int g_len = 16, g_bpm = 100, g_swing = 0, g_playing, g_head = -1;
volatile uint32_t g_play_seq;
int g_cursor, g_mode, g_octave;
volatile int g_knob[NKNOBS];

/* las ruedas de sonido (DISENO.md 5 y 5.1): el sonido de partida */
static const int KNOB_START[NKNOBS] = {30, 45, 40, 25};
#define KNOB_STEP 2                                  /* por clic: de 0 a 100 en 50 clics */
char g_toast[20];
uint32_t g_toast_until, g_saved_until;               /* g_saved_until: "SAVED" en pantalla hasta entonces (0: no) */
int g_debug, g_cpu_avg = -1, g_cpu_max = -1, g_battery = -1;

#define NOTE_F3 53                                   /* la primera tecla del FM-1 */
#define MAX_GESTURE 3                                /* notas por paso (DISENO.md 4.1 y 4.5) */

static uint32_t btn_held;
static int save_pending;                             /* SAVE pulsado: el port guarda (moine_save_pending) */
static int rec_down, rec_fired;                      /* REC mantenido: a los REC_CLEAR_MS borra el patrón */
static uint32_t rec_t0;
static int rec_t0_ok;
#define REC_CLEAR_MS 3000u                           /* DISENO.md 4.5 */
#define SAVED_MS 1500u                               /* lo que dura "SAVED" en pantalla */
static uint32_t now_ms;
static int drawn;                                    /* 0: hay que enviar la pantalla entera */
static uint32_t held[5];                             /* qué está pulsado: bit k de [0] = tecla k; [1..4] = notas MIDI */
static int gesture_n, gesture[MAX_GESTURE];
static uint8_t held_note[160];                       /* la nota que sonó al pulsar cada tecla / nota MIDI */

void moine_toast(const char *text)
{
    int i;
    for (i = 0; i < (int)sizeof g_toast - 1 && text && text[i]; i++)
        g_toast[i] = text[i];
    g_toast[i] = 0;
    g_toast_until = (now_ms + 1200u) | 1u;           /* (nunca 0: 0 es "no hay mensaje") */
}

/* ---- bucle principal -> audio: una cola pequeña de notas en directo ------------------------------
 * Un solo escritor (el bucle) y un solo lector (el audio): cada uno mueve solo su índice. */
#define QN 32u
#define Q_OFF 0x100u                                 /* + nota: soltarla */
#define Q_SILENCE 0xFFFFu
static volatile uint16_t queue[QN];
static volatile uint32_t q_write, q_read;

#define Q_VEL 9                                      /* una nota que empieza: nota | velocidad << Q_VEL */
static void send_live(unsigned ev)                   /* una nota (0..127), Q_OFF + nota o Q_SILENCE */
{
    uint32_t w = q_write;
    if (w - q_read >= QN)
        return;                                      /* llena (no pasa: el audio la vacía cada bloque) */
    queue[w % QN] = (uint16_t)ev;
    q_write = w + 1u;
}

/* ---- audio -> bucle principal: las notas que empiezan a sonar, para la pantalla (scene_play) ----------
 * Un solo escritor (el audio, al golpear una voz) y un solo lector (moine_frame). nota | velocidad << 7. */
static volatile uint16_t anim_q[QN];
static volatile uint32_t a_write, a_read;

static void anim_push(int note, int velocity)
{
    uint32_t w = a_write;
    if (w - a_read >= QN)
        return;                                      /* llena: la pantalla se salta esa nota */
    anim_q[w % QN] = (uint16_t)((unsigned)note | (unsigned)velocity << 7);
    a_write = w + 1u;
}

/* ---- MASTER: el volumen ---------------------------------------------------------------------------
 * El port lo aplica (en el FM-1, fm1-base pasa el volumen a app_render); el motor solo lo enseña en
 * pantalla al moverse. La rueda tiembla un poco: un cambio de menos de ~1 % no cuenta. */
#define MASTER_STEP 40u
static uint32_t master_pos;
static int master_known, volume;

void moine_master(uint32_t pos)
{
    uint32_t d;
    int v;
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
    volume = v;                                      /* (sin mensaje: DISENO.md 5) */
}

uint32_t moine_gain_q12(uint32_t pos)                /* la curva de fm1-base (APP_GAIN): el cuadrado */
{
    if (pos > MOINE_MASTER_MAX)
        pos = MOINE_MASTER_MAX;
    return pos * pos >> 12;
}

/* ---- al encender (DISENO.md 4.9): modo SEQ --------------------------------------------------- */
static uint32_t sample_rate_u = 44100u;
static void seq_audio_reset(void);

void moine_init(uint32_t sample_rate)
{
    int i;
    sample_rate_u = sample_rate;
    voices_init(sample_rate);
    for (i = 0; i < SEQ_STEPS; i++)
        g_step[i] = 0;
    g_len = 16; g_bpm = 100; g_swing = 0; g_playing = 0; g_head = -1;
    g_cursor = 0; g_mode = MODE_SEQ; g_octave = 0;
    save_pending = rec_down = rec_fired = 0;
    g_saved_until = 0;   /* al encender, SEQ (Alberto, 22/12/2026) */
    for (i = 0; i < NKNOBS; i++)
        g_knob[i] = KNOB_START[i];                   /* al encender, siempre el sonido de partida */
    q_write = q_read = 0;
    a_write = a_read = 0;
    btn_held = 0;
    for (i = 0; i < 5; i++)
        held[i] = 0;
    gesture_n = 0;
    now_ms = 0;
    g_toast[0] = 0;
    g_toast_until = 0;
    master_known = 0;
    volume = 0;
    drawn = 0;
    seq_audio_reset();
    ui_init();
    scene_init(0);
}

/* ---- SEQ (DISENO.md 4.5): un gesto = de la primera tecla pulsada hasta soltarlas todas. Al soltar la última, sus
 * notas se suman a las del paso del cursor, hasta 3 y sin repetir. En JAM las teclas solo suenan. ---------- */

static int held_any(void) { return (held[0] | held[1] | held[2] | held[3] | held[4]) != 0u; }

static int step_has(uint32_t w, int note)
{
    int i, n = STEP_COUNT(w);
    for (i = 0; i < n; i++)
        if (STEP_NOTE(w, i) == note)
            return 1;
    return 0;
}

static uint32_t step_add(uint32_t w, int note)       /* una nota más en el paso (si cabe y no está) */
{
    int n = STEP_COUNT(w);
    if (n >= MAX_GESTURE || step_has(w, note))
        return w;
    return (w & ~(3u << 24) & ~(0xFFu << (8 * n))) | (uint32_t)note << (8 * n) | (uint32_t)(n + 1) << 24;
}

/* src: 0..26 una tecla, 32 + n la nota MIDI n (para saber qué se suelta) */
static void note_down(int src, int note, int velocity)
{
    uint32_t *hw = &held[src >> 5], bit = 1u << (src & 31);
    if (note < 0 || note > 127 || (*hw & bit))
        return;
    if (!held_any())
        gesture_n = 0;                               /* empieza un gesto */
    *hw |= bit;
    held_note[src] = 0xFFu;                          /* (una nota que no cabe: no suena, no hay que soltarla) */
    if (g_mode == MODE_SEQ) {
        uint32_t w = g_step[g_cursor];
        int i, in_gesture = 0;
        for (i = 0; i < gesture_n; i++)
            in_gesture |= gesture[i] == note;
        if (!in_gesture && !step_has(w, note)) {
            if (STEP_COUNT(w) + gesture_n >= MAX_GESTURE)
                return;                              /* pasaría de 3: ni se escribe ni suena */
            gesture[gesture_n++] = note;
        }
    }
    held_note[src] = (uint8_t)note;
    send_live((unsigned)note | (unsigned)velocity << Q_VEL);   /* lo que tocas suena al pulsarlo */
}

static void note_up(int src)
{
    uint32_t *hw = &held[src >> 5], bit = 1u << (src & 31);
    if (!(*hw & bit))
        return;                                      /* soltar algo que no estaba pulsado: nada */
    *hw &= ~bit;
    if (held_note[src] != 0xFFu)
        send_live(Q_OFF + held_note[src]);           /* soltar: en directo, se acaba el redoble */
    if (!held_any() && g_mode == MODE_SEQ && gesture_n > 0) {
        uint32_t w = g_step[g_cursor];               /* al soltar la última: el acorde se suma al paso */
        int i;
        for (i = 0; i < gesture_n; i++)
            w = step_add(w, gesture[i]);
        g_step[g_cursor] = w;
    }
    if (!held_any())
        gesture_n = 0;
}

void moine_key(int key, int down, int velocity)
{
    (void)velocity;                                  /* las teclas del FM-1 no tienen fuerza (DISENO.md 3) */
    if (key < 0 || key >= MOINE_NKEYS)
        return;
    if (down)
        note_down(key, NOTE_F3 + key + 12 * g_octave, 127);   /* se graba con la octava activa; sin fuerza: k = 1 */
    else
        note_up(key);
}

void moine_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t type = status & 0xF0u;                   /* cualquier canal */
    if (type == 0x90u && d2 > 0u)
        note_down(32 + (d1 & 0x7F), d1 & 0x7F, d2 & 0x7F);
    else if (type == 0x80u || (type == 0x90u && d2 == 0u))
        note_up(32 + (d1 & 0x7F));
}

/* ---- botones (DISENO.md 6): Play/Stop, REC, JAM/SEQ = SEQ, largo = EDIT, OCT- y OCT+ -------------- */
void moine_button(int btn, int down)
{
    if (btn < 0 || btn >= MOINE_NBTN)
        return;
    if (!down) {
        btn_held &= ~(1u << btn);
        if (btn == MOINE_BTN_REC)
            rec_down = 0;
        return;
    }
    btn_held |= 1u << btn;
    switch (btn) {
    case MOINE_BTN_HOME:
        if (btn_held >> MOINE_BTN_SEL & 1u) {
            g_debug = !g_debug;                      /* SEL + HOME: el modo de depuración */
            moine_toast(g_debug ? "DEPURAR SI" : "DEPURAR NO");
        }
        break;
    case MOINE_BTN_PLAY:                             /* Play desde el paso 1; Stop deja sonar las colas */
        if (g_playing)
            g_playing = 0;
        else {
            g_play_seq = g_play_seq + 1u;
            g_playing = 1;
        }
        break;
    case MOINE_BTN_REC:                              /* en SEQ, borra el paso del cursor y nada más; en JAM, nada */
        if (g_mode == MODE_SEQ)
            g_step[g_cursor] = 0;
        rec_down = 1;                                /* mantenido 3 s, en JAM y en SEQ: el patrón entero (moine_frame */
        rec_fired = 0;                               /* cuenta desde su primer fotograma: el reloj del port no se sabe aquí) */
        rec_t0_ok = 0;
        break;
    case MOINE_BTN_SAVE:                             /* guarda al momento, sin preguntar (DISENO.md 1): lo hace el port */
        save_pending = 1;
        break;
    case MOINE_BTN_SEQ:                              /* JAM <-> SEQ; el patrón sigue */
        g_mode = g_mode == MODE_JAM ? MODE_SEQ : MODE_JAM;
        break;
    case MOINE_BTN_EDIT:                             /* el largo: 8 -> 16 -> 32 -> 8; no se borra nada */
        g_len = g_len == 8 ? 16 : g_len == 16 ? 32 : 8;
        if (g_cursor >= g_len)
            g_cursor = g_len - 1;
        break;
    case MOINE_BTN_OCTDN:
        if (g_octave > -2) g_octave--;
        break;
    case MOINE_BTN_OCTUP:
        if (g_octave < 2) g_octave++;
        break;
    default:
        break;                                       /* el resto, sin uso en v1 */
    }
}

/* ---- ruedas (DISENO.md 5): SELECT = Tempo, ALGORITHM = Swing, PRESETS = Cursor. Sin mensajes ---------- */
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void moine_encoder(int enc, int detents)
{
    if (!detents)
        return;
    switch (enc) {
    case MOINE_ENC_SELECT:
        g_bpm = clampi(g_bpm + detents, 40, 200);
        break;
    case MOINE_ENC_ALGO:
        g_swing = clampi(g_swing + detents, 0, 75);
        break;
    case MOINE_ENC_PRESET: {                         /* el cursor: solo lo mueve esta rueda (también en JAM) */
        int len = g_len;
        g_cursor = ((g_cursor + detents) % len + len) % len;   /* da la vuelta */
        break;
    }
    case MOINE_ENC_K1: case MOINE_ENC_K2: case MOINE_ENC_K3: case MOINE_ENC_K4: {
        int k = enc - MOINE_ENC_K1;                  /* KNOB1-4: Materia, Golpe, Mano, Brasa */
        g_knob[k] = clampi(g_knob[k] + KNOB_STEP * detents, 0, 100);
        break;
    }
    default:
        break;
    }
}

void moine_panic(void) { send_live(Q_SILENCE); }

int moine_debug(void) { return g_debug; }

void moine_battery(int level) { g_battery = level >= 0 && level <= 3 ? level : -1; }   /* 4 (USB) o -1: sin dato */

void moine_cpu(int avg_tenths, int max_tenths)
{
    /* la pantalla la vuelve a dibujar en cada fotograma: no hace falta avisar */
    g_cpu_avg = avg_tenths;
    g_cpu_max = max_tenths;
}

/* ---- el audio: el reloj del patrón y las voces -------------------------------------------------- */
#define CHUNK 256u
static float gain_now, lim_peak, left[CHUNK], right[CHUNK], work[3 * CHUNK];
static uint32_t play_seen;                           /* el último g_play_seq visto */
static int running;
static float step_left;                              /* muestras hasta el siguiente paso */

static void seq_audio_reset(void)
{
    play_seen = g_play_seq;
    running = 0;
    step_left = 0.0f;
    gain_now = 0.0f;
    lim_peak = 0.5f;
}

/* un paso: golpea sus notas y dice cuánto dura. Semicorchea: 60 / tempo / 4 s. El swing retrasa los pasos
 * pares (2, 4, ...: el primero del par dura más y el segundo menos); al 75 %, algo más que un tresillo. */
static void seq_step(void)
{
    int head = g_head, len = g_len, i, n;
    uint32_t w;
    float t = (float)sample_rate_u * 15.0f / (float)g_bpm, d = (float)g_swing * (0.55f / 100.0f);
    head = head + 1 >= len || head < 0 ? 0 : head + 1;   /* fuera del largo: vuelve al paso 1 */
    if (!running) {
        head = 0;
        running = 1;
    }
    g_head = head;
    w = g_step[head];
    n = STEP_COUNT(w);
    for (i = 0; i < n; i++)
        if (voices_play(STEP_NOTE(w, i), 0))
            anim_push(STEP_NOTE(w, i), 127);         /* el patrón no guarda velocidad (DISENO.md 4.1): k = 1 */
    step_left += (head & 1) ? t * (1.0f - d) : t * (1.0f + d);
}

void moine_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    float gain = (float)gain_q12 * (1.0f / 4096.0f);
    /* lo que llega del bucle: notas en directo y el pánico */
    while (q_read != q_write) {
        unsigned ev = queue[q_read % QN];
        q_read = q_read + 1u;
        if (ev == Q_SILENCE)
            voices_silence();
        else if (ev & Q_OFF)
            voices_release((int)(ev & 0x7Fu));
        else if (voices_play((int)(ev & 0x7Fu), 1))  /* sin voz libre, corta la que empezó antes */
            anim_push((int)(ev & 0x7Fu), (int)(ev >> Q_VEL & 0x7Fu));
    }
    /* Play y Stop */
    if (g_play_seq != play_seen) {                   /* Play: desde el paso 1, ya */
        play_seen = g_play_seq;
        running = 0;
        step_left = 0.0f;
    }
    if (!g_playing && running) {                     /* Stop: las colas siguen solas */
        running = 0;
        g_head = -1;
    }
    while (n) {
        uint32_t m = n < CHUNK ? n : CHUNK, i;
        if (g_playing) {
            if (!running || step_left < 1.0f)
                seq_step();                          /* el paso empieza en esta muestra */
            if ((float)m > step_left)
                m = (uint32_t)step_left;             /* hasta el siguiente paso, ni una muestra más */
            if (m == 0u)
                m = 1u;
            step_left -= (float)m;
        }
        for (i = 0; i < m; i++)
            left[i] = right[i] = 0.0f;
        voices_render(left, right, work, m);
        for (i = 0; i < m; i++) {
            float sl, sr, a, b;
            gain_now += (gain - gain_now) * 0.004f;  /* el volumen, suavizado (~5 ms) */
            sl = left[i] * gain_now;
            sr = right[i] * gain_now;
            /* el limitador de Rings (rings/dsp/limiter.h, MIT, Emilie Gillet): sigue el pico de los dos lados
             * (sube al momento, baja despacio) y baja el volumen un momento si pasa de -1 dB, en vez de
             * distorsionar. El mismo para los dos lados: la imagen no se mueve. Sin su SoftLimit: el sonido
             * limpio (DISENO.md 2). */
            a = sl < 0.0f ? -sl : sl;
            b = sr < 0.0f ? -sr : sr;
            a = (a > b ? a : b) * (1.0f / 0.89f);
            if (a > lim_peak)
                lim_peak = a;                        /* (Rings sube en ~20 muestras; aquí, al instante: sin pasarse) */
            else
                lim_peak += 0.00002f * (a - lim_peak);
            if (lim_peak > 1.0f) {
                sl /= lim_peak;
                sr /= lim_peak;
            }
            if (sl > 1.0f) sl = 1.0f;                /* (por si acaso: nunca más de 0 dB) */
            if (sl < -1.0f) sl = -1.0f;
            if (sr > 1.0f) sr = 1.0f;
            if (sr < -1.0f) sr = -1.0f;
            lr[2 * i] = (int32_t)(sl * 8388607.0f);
            lr[2 * i + 1] = (int32_t)(sr * 8388607.0f);
        }
        lr += 2u * m;
        n -= m;
    }
}

/* ---- la pantalla: solo se dibuja lo que cambió --------------------------------------------------- */
static int dirty_y0, dirty_y1;

int moine_frame(uint32_t ms)
{
    int scene;
    while (a_read != a_write) {                      /* las notas que empezaron a sonar: play() */
        unsigned ev = anim_q[a_read % QN];
        a_read = a_read + 1u;
        scene_play((int)(ev & 0x7Fu), (int)(ev >> 7 & 0x7Fu), ms);
    }
    now_ms = ms;
    if (rec_down && !rec_t0_ok) {
        rec_t0 = ms;
        rec_t0_ok = 1;
    }
    if (rec_down && !rec_fired && (int32_t)(ms - rec_t0) >= (int32_t)REC_CLEAR_MS) {
        int i;                                       /* REC mantenido 3 s: los 32 pasos, sin mensaje (DISENO.md 4.5).
                                                      * Largo, tempo, swing, sonido y lo guardado, igual */
        for (i = 0; i < SEQ_STEPS; i++)
            g_step[i] = 0;
        rec_fired = 1;
    }
    if (g_saved_until && (int32_t)(ms - g_saved_until) >= 0)
        g_saved_until = 0;
    if (g_toast_until && (int32_t)(ms - g_toast_until) >= 0)
        g_toast_until = 0;
    if (!drawn) {                                    /* la primera vez: la pantalla entera */
        drawn = 1;
        scene_render_now(ms);
        dirty_y0 = 0;
        dirty_y1 = MOINE_H - 1;
        return 1;
    }
    scene = scene_draw(ms, 1);                       /* una sola pantalla (DISENO.md 7): cada 40 ms */
    return scene && scene_rows(&dirty_y0, &dirty_y1);
}

void moine_dirty_rows(int *y0, int *y1) { *y0 = dirty_y0; *y1 = dirty_y1; }

uint32_t moine_key_leds(void) { return 0; }
uint32_t moine_button_leds(void)                     /* PLAY mientras suena el patrón */
{
    return g_playing ? 1u << MOINE_BTN_PLAY : 0u;
}
const char *moine_toast_now(void) { return g_toast_until ? g_toast : ""; }
int moine_saved_now(void) { return g_saved_until != 0; }

/* ---- para pruebas y simuladores ------------------------------------------------------------------ */
int moine_volume(void) { return volume; }
int moine_knob(int k) { return k >= 0 && k < NKNOBS ? g_knob[k] : -1; }
void moine_knob_exact(int k, float pct) { scene_knob_exact(k, pct); }
void moine_scene_reset(void) { scene_init(now_ms); drawn = 0; }
void moine_scene_note(int note, int velocity) { scene_play(note, velocity, now_ms); }
int moine_octave(void) { return g_octave; }
int moine_mode(void) { return g_mode; }
int moine_cursor(void) { return g_cursor + 1; }
int moine_length(void) { return g_len; }
int moine_tempo(void) { return g_bpm; }
int moine_swing(void) { return g_swing; }
int moine_playing(void) { return g_playing; }
int moine_head(void) { return g_head + 1; }
int moine_voices_active(void) { return voices_active(); }
int moine_sounding(int note) { return voices_sounding(note); }
int moine_sympathetic(void) { return voices_sympathetic(); }
int moine_step_notes(int step) { return step >= 1 && step <= SEQ_STEPS ? STEP_COUNT(g_step[step - 1]) : 0; }
int moine_step_note(int step, int i)
{
    uint32_t w;
    if (step < 1 || step > SEQ_STEPS)
        return -1;
    w = g_step[step - 1];
    return i >= 0 && i < STEP_COUNT(w) ? STEP_NOTE(w, i) : -1;
}

/* ---- SAVE (DISENO.md 1 y 4.9): un solo hueco, se sobrescribe siempre -------------------------------
 * Lo que se guarda: el patrón (32 pasos) y su largo, el sonido (las 4 ruedas), el tempo y el swing. Ni la octava,
 * ni el cursor, ni el modo, ni el volumen. El registro, byte a byte (igual en cualquier máquina):
 *   0..3 "MOIN", 4 versión (1), 5 largo, 6 tempo, 7 swing, 8..11 Materia, Golpe, Mano y Brasa (0..100),
 *   12.. los 32 pasos, 4 bytes cada uno (la palabra del paso, el byte bajo primero). */
#define SAVE_VERSION 1u

int moine_save_pending(void)
{
    int p = save_pending;
    save_pending = 0;
    return p;
}

uint32_t moine_save_get(uint8_t *dst)
{
    int i;
    dst[0] = 'M'; dst[1] = 'O'; dst[2] = 'I'; dst[3] = 'N';
    dst[4] = SAVE_VERSION;
    dst[5] = (uint8_t)g_len;
    dst[6] = (uint8_t)g_bpm;
    dst[7] = (uint8_t)g_swing;
    for (i = 0; i < NKNOBS; i++)
        dst[8 + i] = (uint8_t)g_knob[i];
    for (i = 0; i < SEQ_STEPS; i++) {
        uint32_t w = g_step[i];
        dst[12 + 4 * i] = (uint8_t)w;
        dst[13 + 4 * i] = (uint8_t)(w >> 8);
        dst[14 + 4 * i] = (uint8_t)(w >> 16);
        dst[15 + 4 * i] = (uint8_t)(w >> 24);
    }
    return MOINE_SAVE_BYTES;
}

void moine_saved(int ok)                             /* el port ya lo guardó (ok = 1): "SAVED" */
{
    if (ok)
        g_saved_until = (now_ms + SAVED_MS) | 1u;    /* (nunca 0) */
}

int moine_load(const uint8_t *src, uint32_t n)        /* 0: cargado; -1: no vale (todo sigue como al encender) */
{
    uint32_t step[SEQ_STEPS];
    int i, len, bpm, sw;
    if (!src || n < MOINE_SAVE_BYTES || src[0] != 'M' || src[1] != 'O' || src[2] != 'I' || src[3] != 'N' ||
        src[4] != SAVE_VERSION)
        return -1;
    len = src[5]; bpm = src[6]; sw = src[7];
    if ((len != 8 && len != 16 && len != 32) || bpm < 40 || bpm > 200 || sw > 75)
        return -1;
    for (i = 0; i < NKNOBS; i++)
        if (src[8 + i] > 100)
            return -1;
    for (i = 0; i < SEQ_STEPS; i++) {
        uint32_t w = (uint32_t)src[12 + 4 * i] | (uint32_t)src[13 + 4 * i] << 8 | (uint32_t)src[14 + 4 * i] << 16 |
                     (uint32_t)src[15 + 4 * i] << 24;
        if (w & ~0x037F7F7Fu)                        /* solo 3 notas de 7 bits y cuántas (0..3) */
            return -1;
        step[i] = w;
    }
    for (i = 0; i < SEQ_STEPS; i++)
        g_step[i] = step[i];
    g_len = len; g_bpm = bpm; g_swing = sw;
    for (i = 0; i < NKNOBS; i++)
        g_knob[i] = src[8 + i];
    scene_init(now_ms);                              /* la animación, con el sonido cargado desde el principio */
    drawn = 0;
    return 0;
}
