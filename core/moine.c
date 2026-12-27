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
volatile int g_rec, g_follow, g_erase;
volatile int g_knob[NKNOBS];

/* ---- el vaivén de Mano (KNOB3): donde se deja la rueda, manda; el ir y volver se repite en cada vuelta ----------
 * Con el patrón en marcha, el primer movimiento empieza a escuchar una vuelta; mientras, suena la mano. Al acabar
 * queda, por paso, cuánto se alejó del camino entre donde estaba (A) y donde se dejó (B): llevar la rueda a un sitio
 * y dejarla no deja nada; ir y volver, sí. Suena B más ese desvío, en línea recta de paso a paso: sin saltos, tampoco
 * al volver al paso 1. Tocar la rueda en marcha empieza de nuevo; con el patrón parado solo mueve B.
 * La rueda la escribe el bucle (g_knob, mano_from, mano_touch); lo demás, el audio. */
static volatile int8_t mano_loop[SEQ_STEPS];         /* el desvío de cada paso, -100..100 (lo guarda SAVE) */
static volatile float mano_dev;                      /* el desvío de este momento (0: parado, o mientras se toca) */
static volatile uint32_t mano_touch;                 /* sube con cada movimiento de la rueda */
static volatile int mano_from;                       /* dónde estaba antes de ese movimiento */
static uint32_t mano_seen;
static int mano_hand, mano_count, mano_quiet, mano_a;   /* escuchando; pasos escuchados; pasos sin tocar; A */
static uint32_t mano_mask;                           /* los pasos escuchados */
static uint8_t mano_rec[SEQ_STEPS];
#define MANO_QUIET 2                                 /* si al acabar la vuelta aún se está moviendo, espera a esto */
#define MANO_MIN 6                                   /* un desvío menor (3 clics) no es un vaivén: es afinar */

float mano_now(void) { return m_clampf((float)g_knob[K_MANO] + mano_dev, 0.0f, 100.0f); }
int moine_mano(void) { return (int)(mano_now() + 0.5f); }

static void mano_clear(void)
{
    int i;
    for (i = 0; i < SEQ_STEPS; i++)
        mano_loop[i] = 0;
    mano_dev = 0.0f;
    mano_hand = 0;
    mano_seen = mano_touch;
}

/* las ruedas de sonido (DISENO.md 5 y 5.1): el sonido de partida */
static const int KNOB_START[NKNOBS] = {30, 45, 40, 50};   /* Espacio al 50 % (v1.8) */
#define KNOB_STEP 2                                  /* por clic: de 0 a 100 en 50 clics */
char g_toast[20];
uint32_t g_toast_until, g_saved_until;               /* g_saved_until: "SAVED" en pantalla hasta entonces (0: no) */
int g_theme = THEME_DEFAULT;                         /* los colores (theme.h); GLO los cambia */
static int theme_changed, theme_t0_ok;               /* cambiado y sin guardar aún (moine_theme_pending) */
static uint32_t theme_t0;
#define THEME_SAVE_MS 1500u                          /* se guarda cuando pasa esto sin volver a tocar GLO */
static int splash_on, splash_t0_ok, splash_sent;     /* la pantalla de entrada (moine_splash) */
static int splash_bar;                               /* píxeles de la barra ya cargados */
static uint32_t splash_t0;
/* La barra de carga es de adorno: tres tropezones en 2,5 s. Cada uno, un empujón corto que frena; entre uno y otro,
 * casi parada (avanza un poco, como si trabajara). Momento en ms y hasta dónde llega, en % */
#define SPLASH_PUSH_MS 140
static const struct { int16_t ms, from, to; } SPLASH_STEP[4] = {{0, 0, 0}, {450, 3, 30}, {1250, 36, 68}, {2360, 73, 100}};
static int splash_progress(uint32_t t)               /* t: ms desde que se ve; devuelve píxeles */
{
    int k = 0, from, to, pct10;
    if (t >= 2500u)
        return SPLASH_BAR_W;
    while (k < 3 && (int)t >= SPLASH_STEP[k + 1].ms)
        k++;
    from = SPLASH_STEP[k].from;
    to = SPLASH_STEP[k].to;
    t -= (uint32_t)SPLASH_STEP[k].ms;
    if ((int)t < SPLASH_PUSH_MS) {
        int u = SPLASH_PUSH_MS - (int)t;             /* frena al llegar: 1 - (1 - x)² */
        pct10 = 10 * to - 10 * (to - from) * u * u / (SPLASH_PUSH_MS * SPLASH_PUSH_MS);
    } else if (k < 3)                                /* hasta el siguiente empujón, despacio */
        pct10 = 10 * to + 10 * (SPLASH_STEP[k + 1].from - to) * ((int)t - SPLASH_PUSH_MS) /
                              (SPLASH_STEP[k + 1].ms - SPLASH_STEP[k].ms - SPLASH_PUSH_MS);
    else
        pct10 = 1000;
    return (pct10 * SPLASH_BAR_W + 500) / 1000;
}
static int splash_dismiss(void)                      /* 1: se veía la de entrada; ese toque solo la quita */
{
    int was = splash_on;
    splash_on = 0;
    return was;
}
int g_debug, g_cpu_avg = -1, g_cpu_max = -1, g_battery = -1;

/* GLO: un toque, el theme siguiente; mantenido GLO_METRO_MS, el metrónomo sí / no (Alberto, 27/12/2026) */
static int glo_down, glo_fired, glo_t0_ok;
static uint32_t glo_t0;
#define GLO_METRO_MS 500u
static volatile int g_metro;                         /* 1: suena el metrónomo */

#define NOTE_F3 53                                   /* la primera tecla del FM-1 */
#define MAX_GESTURE 3                                /* notas por paso (DISENO.md 4.1 y 4.5) */

static uint32_t btn_held;
static int save_pending;                             /* SAVE pulsado: el port guarda (moine_save_pending) */
static int rec_down, rec_fired, rec_long;            /* REC mantenido: a los REC_ERASE_MS ya no es un toque, y con el
                                                      * patrón en marcha borra al paso; en SEQ y parado, a los
                                                      * REC_CLEAR_MS borra todo lo de SEQ */
static int rec_tape;                                 /* SEQ: el patrón ha sonado con REC pulsado (borra al paso) */
static int rec_at = -1;                              /* SEQ en marcha: el paso que borra si es un toque; -1: ninguno */
static int sel_combo;                                /* SEL mantenido y HOME pulsado: no cambia el cursor */
static uint32_t rec_t0;
static int rec_t0_ok;
#define REC_CLEAR_MS 3000u                           /* DISENO.md 4.5 */
#define REC_ERASE_MS 300u                            /* DISENO.md 4.6 (v1.7) */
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

/* ---- al encender (DISENO.md 4.9): modo JAM --------------------------------------------------- */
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
    g_cursor = 0; g_mode = MODE_JAM; g_octave = 0;   /* JAM: tocar sin escribir (Alberto, 27/12/2026) */
    glo_down = glo_fired = g_metro = 0;              /* al encender, sin metrónomo */
    rec_tape = 0;
    rec_at = -1;
    save_pending = rec_down = rec_fired = rec_long = sel_combo = 0;
    g_rec = g_erase = 0;
    g_follow = 1;                                    /* en JAM, el cursor sigue el tiempo */
    g_theme = THEME_DEFAULT;                         /* (el port da el guardado: moine_theme_set) */
    theme_changed = theme_t0_ok = 0;
    g_saved_until = 0;
    for (i = 0; i < NKNOBS; i++)
        g_knob[i] = KNOB_START[i];                   /* al encender, siempre el sonido de partida */
    mano_clear();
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

/* v1.6: cada nota del paso lleva su capa en el bit 7 de su byte (STEP_JAM): escrita en SEQ (0) o grabada en JAM (1) */
static int step_layer_count(uint32_t w, int jam)
{
    int i, n = STEP_COUNT(w), c = 0;
    for (i = 0; i < n; i++)
        c += STEP_JAM(w, i) == jam;
    return c;
}

static uint32_t step_clear_layer(uint32_t w, int jam)   /* el paso sin las notas de esa capa */
{
    uint32_t out = 0u;
    int i, n = STEP_COUNT(w), k = 0;
    for (i = 0; i < n; i++)
        if (STEP_JAM(w, i) != jam)
            out |= (w >> (8 * i) & 0xFFu) << (8 * k++);
    return out | (uint32_t)k << 24;
}

/* una nota más en el paso, de esa capa (si no está ya, en ninguna). 3 en total y mandan las de SEQ: si está lleno,
 * una de SEQ ocupa el sitio de la última de JAM; una de JAM no entra */
static uint32_t step_add(uint32_t w, int note, int jam)
{
    int n = STEP_COUNT(w);
    if (step_has(w, note))
        return w;
    if (n >= MAX_GESTURE) {
        int i, last = -1;
        if (jam)
            return w;
        for (i = 0; i < n; i++)
            if (STEP_JAM(w, i))
                last = i;
        if (last < 0)
            return w;
        for (i = last; i < n - 1; i++)           /* quita esa de JAM: las de después, un sitio antes */
            w = (w & ~(0xFFu << (8 * i))) | (w >> 8 & (0xFFu << (8 * i)));
        n--;
    }
    return (w & ~(3u << 24) & ~(0xFFu << (8 * n))) | ((uint32_t)note | (jam ? 0x80u : 0u)) << (8 * n) |
           (uint32_t)(n + 1) << 24;
}

int cursor_view(void)                                /* en JAM con el cursor en marcha, el cabezal (si suena) */
{
    int h = g_head;
    return g_mode == MODE_JAM && g_follow && h >= 0 && h < g_len ? h : g_cursor;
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
            if (step_layer_count(w, 0) + gesture_n >= MAX_GESTURE)
                return;                              /* pasaría de 3 de SEQ: ni se escribe ni suena */
            gesture[gesture_n++] = note;
        }
    } else if (g_rec && !g_follow) {                 /* JAM grabando con el cursor fijo: el gesto (suena siempre) */
        int i, in_gesture = 0;
        for (i = 0; i < gesture_n; i++)
            in_gesture |= gesture[i] == note;
        if (!in_gesture && gesture_n < MAX_GESTURE)
            gesture[gesture_n++] = note;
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
            w = step_add(w, gesture[i], 0);
        g_step[g_cursor] = w;
    } else if (!held_any() && g_mode == MODE_JAM && g_rec && !g_follow && gesture_n > 0) {
        uint32_t w = step_clear_layer(g_step[g_cursor], 1);   /* JAM, cursor fijo: el gesto sustituye lo de JAM */
        int i;
        for (i = 0; i < gesture_n; i++)
            w = step_add(w, gesture[i], 1);          /* (en el sitio que dejen las de SEQ) */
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
    if (down && splash_dismiss())
        return;
    if (down)
        note_down(key, NOTE_F3 + key + 12 * g_octave, 127);   /* se graba con la octava activa; sin fuerza: k = 1 */
    else
        note_up(key);
}

void moine_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t type = status & 0xF0u;                   /* cualquier canal */
    if (type == 0x90u && d2 > 0u && splash_dismiss())
        return;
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
        if (!(btn_held >> btn & 1u))
            return;
        btn_held &= ~(1u << btn);
        if (btn == MOINE_BTN_REC) {
            if (g_mode == MODE_JAM && !rec_long)
                g_rec = !g_rec;                      /* JAM: REC corto = grabar sí / no (mantenido, no) */
            if (g_mode == MODE_SEQ && !rec_long && rec_at >= 0)   /* SEQ en marcha: un toque, el paso del cursor */
                g_step[rec_at] = step_clear_layer(g_step[rec_at], 0);
            rec_at = -1;
            rec_down = rec_long = 0;
            g_erase = 0;
        } else if (btn == MOINE_BTN_GLO) {
            if (glo_down && !glo_fired) {            /* un toque: el theme siguiente */
                moine_theme_set((g_theme + 1) % NTHEMES);
                theme_changed = 1;
                theme_t0_ok = 0;
            }
            glo_down = 0;
        } else if (btn == MOINE_BTN_SEL) {
            if (g_mode == MODE_JAM && !sel_combo)
                g_follow = !g_follow;                /* JAM: SEL = cursor fijo / en marcha (no si fue SEL + HOME) */
            sel_combo = 0;
        }
        return;
    }
    if (splash_dismiss())
        return;
    btn_held |= 1u << btn;
    switch (btn) {
    case MOINE_BTN_GLO:                              /* al soltar, el theme siguiente; mantenido, el metrónomo (moine_frame) */
        glo_down = 1;
        glo_fired = glo_t0_ok = 0;
        break;
    case MOINE_BTN_HOME:
        if (btn_held >> MOINE_BTN_SEL & 1u) {
            sel_combo = 1;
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
            rec_tape = 1;
        }
        break;
    case MOINE_BTN_SEL:
        sel_combo = 0;                               /* (cambia el cursor al soltarlo) */
        break;
    case MOINE_BTN_REC:                              /* en SEQ, borra lo de SEQ del paso del cursor: parado, ya; en marcha,
                                                      * al soltar, si fue un toque (mantenido, borra al paso) */
        rec_tape = g_playing;
        rec_at = g_mode == MODE_SEQ && g_playing ? g_cursor : -1;
        if (g_mode == MODE_SEQ && !g_playing)
            g_step[g_cursor] = step_clear_layer(g_step[g_cursor], 0);
        rec_down = 1;                                /* mantenido: lo cuenta moine_frame desde su primer fotograma (el */
        rec_fired = rec_long = 0;                    /* reloj del port no se sabe aquí) */
        rec_t0_ok = 0;
        break;
    case MOINE_BTN_SAVE:                             /* guarda al momento, sin preguntar (DISENO.md 1): lo hace el port */
        save_pending = 1;
        break;
    case MOINE_BTN_SEQ:                              /* JAM <-> SEQ; el patrón sigue */
        g_mode = g_mode == MODE_JAM ? MODE_SEQ : MODE_JAM;
        rec_at = -1;                                 /* con REC pulsado: lo de un modo no sigue en el otro */
        rec_tape = 0;
        rec_fired = 1;
        if (g_mode == MODE_SEQ)
            g_rec = g_erase = 0;                     /* pasar a SEQ apaga la grabación de JAM (y el borrado) */
        else
            g_follow = 1;                            /* entrar en JAM: el cursor siempre sigue el tiempo, sin recordar
                                                      * cómo se dejó (Alberto, 27/12/2026); SEL lo fija mientras tanto */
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
    if (splash_dismiss())
        return;
    switch (enc) {
    case MOINE_ENC_SELECT:
        g_bpm = clampi(g_bpm + detents, 40, 200);
        break;
    case MOINE_ENC_ALGO:
        g_swing = clampi(g_swing + detents, 0, 75);
        break;
    case MOINE_ENC_PRESET: {                         /* el cursor fijo: solo lo mueve esta rueda */
        int len = g_len;
        if (g_mode == MODE_JAM && g_follow)
            break;                                   /* en JAM con el cursor en marcha, nada */
        g_cursor = ((g_cursor + detents) % len + len) % len;   /* da la vuelta */
        break;
    }
    case MOINE_ENC_K1: case MOINE_ENC_K2: case MOINE_ENC_K3: case MOINE_ENC_K4: {
        int k = enc - MOINE_ENC_K1;                  /* KNOB1-4: Materia, Golpe, Mano, Espacio */
        int from = k == K_MANO ? moine_mano() : g_knob[k];   /* Mano, desde donde suena: sin salto al tocarla */
        g_knob[k] = clampi(from + KNOB_STEP * detents, 0, 100);
        if (k == K_MANO) {
            mano_from = from;
            mano_touch = mano_touch + 1u;
            mano_dev = 0.0f;
        }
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
static float step_left, step_len;                    /* muestras hasta el siguiente paso; lo que dura el de ahora */

/* ---- grabar en JAM con el cursor en marcha, como una cinta (DISENO.md 4.6, v1.7). En el audio, que sabe en qué
 * momento del paso suena cada nota. Grabar solo suma: lo que se toca cae en el paso más cercano (en la primera mitad
 * del paso, en ese; en la segunda, en el siguiente). Una nota grabada en el paso siguiente ya la estás tocando: ese
 * paso no la vuelve a golpear en esta pasada. Con REC mantenido (g_erase), cada paso al que llega el cabezal (y el
 * de ese momento) se queda sin lo de JAM antes de sonar; si mientras tanto se graba en el siguiente, se limpia antes
 * y no se vuelve a limpiar al llegar. Lo de SEQ, nunca. */
static int next_clean;                               /* 1: el paso siguiente ya se limpió (borrando) en esta pasada */
static int erase_seen;                               /* el último g_erase visto */
static int skip_step = -1, skip_n, skip_note[MAX_GESTURE];

static int tape_on(void) { return g_follow && g_mode == MODE_JAM && g_playing && running; }
static int erase_layer(void)                         /* REC mantenido en marcha: la capa que borra (0 SEQ, 1 JAM); -1: no */
{
    if (!g_erase || !g_playing || !running)
        return -1;
    return g_mode == MODE_SEQ ? 0 : g_follow ? 1 : -1;
}
static int next_of(int h) { return h + 1 >= g_len || h < 0 ? 0 : h + 1; }

static void tape_clean_next(void)
{
    int nx = next_of(g_head);
    if (next_clean)
        return;
    g_step[nx] = step_clear_layer(g_step[nx], 1);
    next_clean = 1;
}

static void tape_record(int note)
{
    int h = g_head, at;
    uint32_t w, nw;
    if (h < 0 || h >= g_len)
        return;
    at = (step_len - step_left) * 2.0f < step_len ? h : next_of(h);
    if (at != h && g_erase)
        tape_clean_next();                           /* borrando y grabando a la vez: sustituye */
    w = g_step[at];
    nw = step_add(w, note, 1);
    if (nw == w)
        return;                                      /* ya estaba, o el paso está lleno (mandan las de SEQ) */
    g_step[at] = nw;
    if (at != h) {
        if (skip_step != at)
            skip_n = 0;
        skip_step = at;
        if (skip_n < MAX_GESTURE)
            skip_note[skip_n++] = note;
    }
}

static void mano_commit(void)                        /* se acabó de escuchar: el vaivén, si lo hay */
{
    int b = g_knob[K_MANO], lo = mano_a < b ? mano_a : b, hi = mano_a < b ? b : mano_a, i, big = 0;
    for (i = 0; i < SEQ_STEPS; i++) {
        int v = mano_rec[i], d = !(mano_mask >> i & 1u) ? 0 : v > hi ? v - hi : v < lo ? v - lo : 0;
        mano_loop[i] = (int8_t)d;
        if (d >= MANO_MIN || d <= -MANO_MIN)
            big = 1;
    }
    for (i = 0; i < SEQ_STEPS && !big; i++)
        mano_loop[i] = 0;
    mano_hand = 0;
}

static void mano_listen(void)                        /* ¿se ha movido la rueda? */
{
    int i;
    if (mano_touch == mano_seen)
        return;
    mano_seen = mano_touch;
    if (!g_playing)
        return;                                      /* parado: solo cambia el punto de apoyo */
    mano_quiet = 0;
    mano_dev = 0.0f;
    if (mano_hand)
        return;
    mano_hand = 1;
    mano_count = 0;
    mano_mask = 0u;
    mano_a = mano_from;
    for (i = 0; i < SEQ_STEPS; i++)
        mano_loop[i] = 0;
}

static void mano_step(int head)                      /* empieza un paso */
{
    if (mano_hand) {
        if (mano_count >= g_len && mano_mask >> head & 1u)
            mano_a = mano_rec[head];                 /* más de una vuelta sin parar: vale la última */
        mano_rec[head] = (uint8_t)g_knob[K_MANO];
        mano_mask |= 1u << head;
        mano_count++;
        if (mano_count >= g_len && mano_quiet >= MANO_QUIET)
            mano_commit();
        mano_quiet++;
    }
    mano_dev = mano_hand ? 0.0f : (float)mano_loop[head];
}

static void mano_glide(void)                         /* dentro del paso: hacia el desvío del siguiente */
{
    int h = g_head;
    float a, t;
    if (mano_hand || h < 0 || h >= SEQ_STEPS || step_len <= 0.0f)
        return;
    a = (float)mano_loop[h];
    t = m_clampf(1.0f - step_left / step_len, 0.0f, 1.0f);
    mano_dev = a + ((float)mano_loop[next_of(h)] - a) * t;
}

/* ---- el metrónomo: una nota corta de madera, afinada (dos senos que se apagan solos). La negra, y la primera del
 * compás una cuarta por encima; por debajo de METRO_SLOW BPM, también las corcheas, más flojas: con las negras tan
 * separadas cuesta mantener el tempo. Con el patrón en marcha lo llevan sus pasos (el swing no lo mueve: solo retrasa
 * las semicorcheas pares); parado, sigue solo. Pasa por el volumen de MASTER y no se graba. */
#define METRO_SLOW 80
#define METRO_HZ_1 1046.5f                           /* Do6, el primer tiempo */
#define METRO_HZ 784.0f                              /* Sol5, los demás */
#define METRO_LEVEL 0.20f
#define METRO_TAU 0.055f                             /* lo que tarda en apagarse, en segundos; el golpe, METRO_TAU_HIT */
#define METRO_TAU_HIT 0.010f
static struct { float re, im, c, s; } metro_osc[2];  /* cada seno: un punto que gira y se acerca al centro */
static int metro_seen, metro_ring, metro_n;          /* metro_n: la corchea que toca, 0..7 */
static float metro_left;                             /* parado: muestras hasta la siguiente corchea */

static void metro_hit(int n)
{
    float sr = (float)sample_rate_u, hz = n == 0 ? METRO_HZ_1 : METRO_HZ, level = n == 0 ? 1.0f : 0.8f;
    int k;
    if (n & 1) {
        if (g_bpm >= METRO_SLOW)
            return;
        level = 0.4f;
    }
    for (k = 0; k < 2; k++) {
        float w = 2.0f * M_PI_F * hz * (k ? 4.0f : 1.0f) / sr;   /* (el segundo armónico de una marimba: x4) */
        float r = m_expf(-1.0f / ((k ? METRO_TAU_HIT : METRO_TAU) * sr));
        metro_osc[k].c = r * m_cosf(w);
        metro_osc[k].s = r * m_sinf(w);
        metro_osc[k].re += METRO_LEVEL * level * (k ? 0.25f : 1.0f);   /* suena im: empieza sin salto, sin clic */
    }
    metro_ring = (int)(sr * METRO_TAU * 9.0f);       /* a -78 dB, callado */
}

static float metro_eighth(void) { return (float)sample_rate_u * 30.0f / (float)g_bpm; }

static void metro_render(float *l, float *r, uint32_t n)
{
    uint32_t i;
    int k;
    if (metro_ring <= 0)
        return;
    for (k = 0; k < 2; k++) {
        float x = metro_osc[k].re, y = metro_osc[k].im, c = metro_osc[k].c, s = metro_osc[k].s;
        for (i = 0; i < n; i++) {
            float t = x * c - y * s;
            y = x * s + y * c;
            x = t;
            l[i] += y;
            r[i] += y;
        }
        metro_osc[k].re = x;
        metro_osc[k].im = y;
    }
    metro_ring -= (int)n;
    if (metro_ring <= 0)
        metro_osc[0].re = metro_osc[0].im = metro_osc[1].re = metro_osc[1].im = 0.0f;
}

static void seq_audio_reset(void)
{
    metro_seen = metro_n = 0;
    metro_ring = 1;
    metro_left = 0.0f;
    metro_render(left, right, 1u);                   /* (calla lo que sonara) */
    play_seen = g_play_seq;
    running = 0;
    step_left = step_len = 0.0f;
    next_clean = erase_seen = 0;
    skip_step = -1;
    gain_now = 0.0f;
    lim_peak = 0.5f;
}

/* un paso: golpea sus notas y dice cuánto dura. Semicorchea: 60 / tempo / 4 s. El swing retrasa los pasos
 * pares (2, 4, ...: el primero del par dura más y el segundo menos); al 75 %, algo más que un tresillo. */
static void seq_step(void)
{
    int head = g_head, len = g_len, i, n, el;
    uint32_t w;
    float t = (float)sample_rate_u * 15.0f / (float)g_bpm, d = (float)g_swing * (0.55f / 100.0f);
    head = head + 1 >= len || head < 0 ? 0 : head + 1;   /* fuera del largo: vuelve al paso 1 */
    if (!running) {
        head = 0;
        running = 1;
    }
    g_head = head;
    if (g_metro && !(head & 1))
        metro_hit(head >> 1 & 7);
    mano_step(head);                                 /* antes de golpear sus notas */
    el = erase_layer();
    if (el >= 0 && !(el && next_clean))              /* borrando: el paso al que llega, sin lo de ese modo */
        g_step[head] = step_clear_layer(g_step[head], el);
    next_clean = 0;
    w = g_step[head];
    n = STEP_COUNT(w);
    for (i = 0; i < n; i++) {
        int note = STEP_NOTE(w, i), k, skip = 0;
        if (head == skip_step)
            for (k = 0; k < skip_n; k++)
                skip |= skip_note[k] == note;        /* recién grabada: ya la estás tocando */
        if (!skip && voices_play(note, 0))
            anim_push(note, 127);                    /* el patrón no guarda velocidad (DISENO.md 4.1): k = 1 */
    }
    if (head == skip_step)
        skip_step = -1;
    step_len = (head & 1) ? t * (1.0f - d) : t * (1.0f + d);
    step_left += step_len;
}

void moine_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    float gain = (float)gain_q12 * (1.0f / 4096.0f);
    mano_listen();
    /* lo que llega del bucle: notas en directo y el pánico */
    while (q_read != q_write) {
        unsigned ev = queue[q_read % QN];
        q_read = q_read + 1u;
        if (ev == Q_SILENCE)
            voices_silence();
        else if (ev & Q_OFF)
            voices_release((int)(ev & 0x7Fu));
        else {
            if (tape_on() && g_rec)
                tape_record((int)(ev & 0x7Fu));      /* JAM grabando con el cursor en marcha */
            if (voices_play((int)(ev & 0x7Fu), 1))   /* sin voz libre, corta la que empezó antes */
                anim_push((int)(ev & 0x7Fu), (int)(ev >> Q_VEL & 0x7Fu));
        }
    }
    /* Play y Stop */
    if (g_play_seq != play_seen) {                   /* Play: desde el paso 1, ya */
        play_seen = g_play_seq;
        if (running && mano_hand)
            mano_commit();                           /* (Stop y Play en el mismo bloque) */
        running = 0;
        step_left = 0.0f;
        next_clean = 0;
        skip_step = -1;
    }
    if (g_erase != erase_seen) {                     /* empieza a borrar: el paso de ese momento, ya */
        erase_seen = g_erase;
        int at = g_head, el = erase_layer();
        if (el >= 0 && at >= 0 && at < g_len)
            g_step[at] = step_clear_layer(g_step[at], el);
    }
    if (!g_playing && running) {                     /* Stop: las colas siguen solas */
        metro_n = ((g_head >> 1) + 1) & 7;           /* el metrónomo sigue, sin perder el paso */
        metro_left = step_left + (g_head & 1 ? 0.0f : metro_eighth() * 0.5f);
        running = 0;
        g_head = -1;
        if (mano_hand)
            mano_commit();                           /* parar a media vuelta: queda lo hecho hasta aquí */
        mano_dev = 0.0f;
    }
    if (g_metro != metro_seen) {
        metro_seen = g_metro;
        metro_n = 0;                                 /* parado, empieza ya, por el primer tiempo */
        metro_left = 0.0f;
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
            mano_glide();
            step_left -= (float)m;
        } else if (metro_seen) {
            if (metro_left < 1.0f) {
                metro_hit(metro_n);
                metro_n = (metro_n + 1) & 7;
                metro_left += metro_eighth();
            }
            if ((float)m > metro_left)
                m = (uint32_t)metro_left;
            metro_left -= (float)m;
        }
        for (i = 0; i < m; i++)
            left[i] = right[i] = 0.0f;
        voices_render(left, right, work, m);
        metro_render(left, right, m);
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
    if (rec_down && (int32_t)(ms - rec_t0) >= (int32_t)REC_ERASE_MS)
        rec_long = 1;                                /* ya no es un toque */
    g_erase = rec_down && rec_long && (g_mode == MODE_JAM ? g_follow : rec_tape);   /* en marcha, borra al paso (audio) */
    if (rec_down && !rec_fired && g_mode == MODE_SEQ && !rec_tape && (int32_t)(ms - rec_t0) >= (int32_t)REC_CLEAR_MS) {
        int i;                                       /* SEQ, parado: REC mantenido 3 s, lo de SEQ de los 32 pasos, sin mensaje
                                                      * (DISENO.md 4.5). Largo, tempo, swing, sonido y lo guardado, igual */
        for (i = 0; i < SEQ_STEPS; i++)
            g_step[i] = step_clear_layer(g_step[i], 0);
        rec_fired = 1;
    }
    if (g_saved_until && (int32_t)(ms - g_saved_until) >= 0)
        g_saved_until = 0;
    if (g_toast_until && (int32_t)(ms - g_toast_until) >= 0)
        g_toast_until = 0;
    if (glo_down && !glo_t0_ok) {
        glo_t0 = ms;
        glo_t0_ok = 1;
    }
    if (glo_down && !glo_fired && ms - glo_t0 >= GLO_METRO_MS) {
        g_metro = !g_metro;                          /* al llegar, sin esperar a soltar */
        glo_fired = 1;
    }
    if (theme_changed && !theme_t0_ok) {
        theme_t0 = ms;
        theme_t0_ok = 1;
    }
    if (splash_on) {                                 /* la pantalla de entrada: quieta, y lo demás sigue por debajo */
        if (!splash_t0_ok) {
            splash_t0 = ms;
            splash_t0_ok = 1;
        }
        scene_draw(ms, 0);
        if (splash_bar < SPLASH_BAR_W || !splash_sent) {   /* al acabar, "press any button" hasta que se toque algo */
            int bar = splash_progress(ms - splash_t0), all = !splash_sent;
            if (bar == splash_bar && !all)
                return 0;
            splash_bar = bar;
            splash_sent = 1;
            dl_splash(bar);
            dirty_y0 = all ? 0 : SPLASH_ASK_Y;
            dirty_y1 = all ? MOINE_H - 1 : SPLASH_ASK_Y + SPLASH_ASK_H - 1;
            return 1;
        }
        return 0;
    }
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

/* La pantalla de entrada. Vale antes de moine_init (el FM-1 la enseña mientras arranca lo demás) */
void moine_splash(void)
{
    ui_init();
    dl_splash(0);
    splash_bar = 0;
    splash_on = 1;
    splash_t0_ok = splash_sent = 0;
    drawn = 0;                                       /* al quitarla, la pantalla entera */
    dirty_y0 = 0;
    dirty_y1 = MOINE_H - 1;
}
int moine_splash_now(void) { return splash_on; }

/* ---- el theme: se guarda solo, aparte de SAVE -------------------------------------------------------- */
int moine_theme(void) { return g_theme; }
void moine_theme_set(int t)
{
    if (t < 0 || t >= NTHEMES)
        return;                                      /* (lo guardado no vale: se queda el que hay) */
    g_theme = t;
    drawn = 0;
}
int moine_theme_pending(void)
{
    if (!theme_changed || !theme_t0_ok || now_ms - theme_t0 < THEME_SAVE_MS)
        return -1;
    theme_changed = 0;
    return g_theme;
}

void moine_dirty_rows(int *y0, int *y1) { *y0 = dirty_y0; *y1 = dirty_y1; }

uint32_t moine_key_leds(void) { return 0; }
uint32_t moine_button_leds(void)                     /* PLAY mientras suena el patrón; REC, grabando; GLO, el metrónomo */
{
    return (g_playing ? 1u << MOINE_BTN_PLAY : 0u) | (g_rec ? 1u << MOINE_BTN_REC : 0u) |
           (g_metro ? 1u << MOINE_BTN_GLO : 0u);
}
const char *moine_toast_now(void) { return g_toast_until ? g_toast : ""; }
int moine_saved_now(void) { return g_saved_until != 0; }
int moine_rec(void) { return g_rec; }
int moine_metro(void) { return g_metro; }
int moine_follow(void) { return g_follow; }
int moine_cursor_view(void) { return cursor_view() + 1; }
int moine_step_jam(int step) { return step >= 1 && step <= SEQ_STEPS ? step_layer_count(g_step[step - 1], 1) : 0; }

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
 *   0..3 "MOIN", 4 versión (1), 5 largo, 6 tempo, 7 swing, 8..11 Materia, Golpe, Mano y Espacio (0..100),
 *   12.. los 32 pasos, 4 bytes cada uno (la palabra del paso, el byte bajo primero). La versión 1 (sin capas: todo
 *   de SEQ) también se carga.
 *   140.. el vaivén de Mano, un byte con signo por paso (desde la versión 3; las anteriores, de 140 bytes, sin él). */
#define SAVE_VERSION 3u                              /* v2: cada nota lleva su capa (bit 7); v3: el vaivén de Mano */
#define SAVE_V2_BYTES 140u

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
        dst[SAVE_V2_BYTES + i] = (uint8_t)mano_loop[i];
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
    if (!src || n < SAVE_V2_BYTES || src[0] != 'M' || src[1] != 'O' || src[2] != 'I' || src[3] != 'N' ||
        src[4] < 1u || src[4] > SAVE_VERSION || (src[4] == 3u && n < MOINE_SAVE_BYTES))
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
        if (w & ~(src[4] == 1u ? 0x037F7F7Fu : 0x03FFFFFFu))   /* 3 notas (7 bits + su capa) y cuántas (0..3) */
            return -1;
        step[i] = w;
        if (src[4] == 3u && ((int8_t)src[SAVE_V2_BYTES + i] > 100 || (int8_t)src[SAVE_V2_BYTES + i] < -100))
            return -1;
    }
    for (i = 0; i < SEQ_STEPS; i++)
        g_step[i] = step[i];
    g_len = len; g_bpm = bpm; g_swing = sw;
    for (i = 0; i < NKNOBS; i++)
        g_knob[i] = src[8 + i];
    mano_clear();
    for (i = 0; i < SEQ_STEPS && src[4] == 3u; i++)
        mano_loop[i] = (int8_t)src[SAVE_V2_BYTES + i];
    scene_init(now_ms);                              /* la animación, con el sonido cargado desde el principio */
    drawn = 0;
    return 0;
}
