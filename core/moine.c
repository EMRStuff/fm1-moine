/* Moine: el panel, el patrón y el audio (docs/DISENO.md 3, 4, 5 y 6; JAM y CUR, una sola pantalla).
 *
 * Dos lados: el bucle principal (teclas, botones, ruedas, MIDI, pantalla) y el audio (moine_render).
 * El bucle escribe el patrón y los mandos (internal.h); las notas que tocas en directo le llegan al audio
 * por una cola. El audio lleva el reloj del patrón, golpea las voces y dice qué paso suena (g_head). */
#include "internal.h"

/* ---- lo compartido ------------------------------------------------------------------------------ */
volatile uint32_t g_step[SEQ_STEPS];
volatile int g_len = 16, g_bpm = 100, g_swing = 0, g_playing, g_head = -1, g_drum_head = -1;
volatile uint32_t g_play_seq;
int g_cursor, g_mode, g_octave, g_page;
volatile int g_rec, g_follow, g_erase;
volatile int g_knob[NALL];                           /* donde está cada rueda; lo que suena, knob_now (vaiven.c) */

/* las ruedas de sonido (DISENO.md 5 y 5.1): el sonido de partida */
static const int KNOB_START[NKNOBS] = {50, 50, 50, 50};   /* todas en el centro (Alberto, 27/12/2026) */
#define LFO_PHASE 10                                 /* la fase del LFO, en grados por clic */
#define LFO_SHAPE 10                                 /* su forma: de seno a cuadrado en 10 clics */
#define LFO_AMT 5                                    /* y su cantidad: de 0 a +-50 en 10 clics */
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
int g_debug, g_cpu_avg = -1, g_cpu_max = -1, g_battery = -1, g_lcd = -1, g_fps = -1;

/* GLO: un toque, el theme siguiente; mantenido GLO_METRO_MS, el metrónomo sí / no (Alberto, 27/12/2026) */
static int glo_down, glo_fired, glo_t0_ok;
static uint32_t glo_t0;
#define GLO_METRO_MS 500u
/* GLO mantenido GLO_RESET_MS: la pregunta de reiniciar (Alberto, 27/12/2026), en una pantalla limpia. Solo responde KNOB4: a la
 * izquierda "yes", a la derecha "no". El elegido se ilumina ASK_LIT_MS y se hace. Mientras, el resto del panel no hace nada */
#define GLO_RESET_MS 5000u
#define ASK_LIT_MS 500u
enum { ASK_NONE, ASK_OPEN, ASK_YES, ASK_NO, ASK_RESET };   /* ASK_RESET: el audio lo está borrando */
static int glo_long;                                 /* esta vez ya ha preguntado */
static int ask, ask_shown, ask_t0_ok;                /* ask_shown: lo que ya se ha dibujado (2: nada) */
static uint32_t ask_t0;
static volatile int reset_req;                       /* el bucle lo pone a 1; el audio reinicia lo suyo y lo pone a 0 */
static int save_quiet;                               /* este guardado es el del reinicio: sin "SAVED" */
static volatile int g_metro;                         /* 1: suena el metrónomo (con el patrón en marcha) */

#define NOTE_F3 53                                   /* la primera tecla del FM-1 */
#define MAX_GESTURE 3                                /* notas por paso (DISENO.md 4.1 y 4.5) */

static uint32_t btn_held;
static int save_pending;                             /* SAVE pulsado: el port guarda (moine_save_pending) */
static int rec_down, rec_fired, rec_long;            /* REC mantenido: a los REC_ERASE_MS ya no es un toque, y con el
                                                      * patrón en marcha borra al paso; en CUR y parado, a los
                                                      * REC_CLEAR_MS vacía los 32 pasos */
static int rec_tape;                                 /* el patrón ha sonado con REC pulsado (borra al paso) */
static int rec_at = -1;                              /* CUR: el paso que vacía si es un toque; -1: ninguno */
/* DRM: las teclas blancas, de Fa a Sol, son los 16 pasos; las cuatro primeras negras, los sonidos */
#define KEY_BLACK 0x252A52Au                         /* bit k: la tecla k es negra */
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
#define Q_DRUM 0x80u                                 /* + sonido: un golpe de batería (0x80 no es de ninguna nota) */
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
 * Un solo escritor (el audio, al golpear una voz) y un solo lector (moine_frame). nota | velocidad << 7 | A_SEQ. */
#define A_SEQ 0x4000u                                /* la toca el patrón: enciende su tecla */
static volatile uint16_t anim_q[QN];
static volatile uint32_t a_write, a_read;

static void anim_push(int note, int velocity, unsigned seq)
{
    uint32_t w = a_write;
    if (w - a_read >= QN)
        return;                                      /* llena: la pantalla se salta esa nota */
    anim_q[w % QN] = (uint16_t)((unsigned)note | (unsigned)velocity << 7 | seq);
    a_write = w + 1u;
}

/* las teclas que se iluminan: las notas que va tocando el patrón, KEY_LIT_MS cada una, para ver en qué escala está (Alberto,
 * 27/12/2026). Con la octava activa: la tecla que hay que pulsar para que suene esa nota. Si cae fuera del teclado, la
 * misma nota en la octava más cercana que haya */
#define KEY_LIT_MS 160u
static uint32_t key_lit[MOINE_NKEYS];                /* hasta cuándo (0: apagada) */

static void key_light(int note, uint32_t ms)
{
    int k = note - 53 - 12 * g_octave;               /* (53: NOTE_F3, la primera tecla) */
    while (k < 0) k += 12;
    while (k >= MOINE_NKEYS) k -= 12;
    key_lit[k] = (ms + KEY_LIT_MS) | 1u;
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

/* EL ESTADO DE PARTIDA, en un solo sitio: al encender sin nada guardado y al reiniciar (GLO 5 s). Lo que se añada al sinte y
 * se pueda cambiar, aquí también. Dos mitades, porque cada lado escribe lo suyo: lo que suena (en marcha, desde el audio) y
 * lo del panel (el bucle). El theme va aparte (moine_init, reset_finish). */
static void default_sound(void)
{
    int i;
    g_playing = 0;
    g_rec = g_erase = 0;
    g_metro = 0;
    g_len = 16; g_bpm = 100; g_swing = 0;
    for (i = 0; i < SEQ_STEPS; i++)
        g_step[i] = 0;
    for (i = 0; i < NKNOBS; i++)
        g_knob[i] = KNOB_START[i];
    vaiven_clear();
    lfo_default((float)sample_rate_u);
    for (i = 0; i < NFX; i++)
        g_fx[i] = 0;
    drums_default();
}

static void default_panel(void)
{
    int i;
    g_page = PAGE_SOUND;
    g_drum_sel = 0;
    g_cursor = 0; g_mode = MODE_JAM; g_octave = 0;   /* JAM: tocar sin escribir (Alberto, 27/12/2026) */
    glo_down = glo_fired = glo_long = 0;
    rec_tape = 0;
    rec_at = -1;
    save_pending = rec_down = rec_fired = rec_long = sel_combo = 0;
    g_follow = 1;                                    /* en JAM, el cursor sigue el tiempo */
    g_saved_until = 0;
    g_toast[0] = 0;
    g_toast_until = 0;
    gesture_n = 0;
    for (i = 0; i < MOINE_NKEYS; i++)
        key_lit[i] = 0;
}

void moine_init(uint32_t sample_rate)
{
    int i;
    sample_rate_u = sample_rate;
    voices_init(sample_rate);
    drums_init(sample_rate);
    default_sound();
    default_panel();
    g_head = g_drum_head = -1;
    lfo_play();
    g_theme = THEME_DEFAULT;                         /* (el port da el guardado: moine_theme_set) */
    theme_changed = theme_t0_ok = 0;
    ask = save_quiet = 0;
    reset_req = 0;
    q_write = q_read = 0;
    a_write = a_read = 0;
    btn_held = 0;
    for (i = 0; i < 5; i++)
        held[i] = 0;
    now_ms = 0;
    master_known = 0;
    volume = 0;
    drawn = 0;
    seq_audio_reset();
    ui_init();
    scene_init(0);
}

/* ---- CUR (DISENO.md 4.5): un gesto = de la primera tecla pulsada hasta soltarlas todas. Al soltar la última, sus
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

/* una nota más en el paso, si no está ya y cabe (3). Un solo patrón, sin capas: da igual en qué modo se escribió cada nota
 * (Alberto, 28/12/2026) */
static uint32_t step_add(uint32_t w, int note)
{
    int n = STEP_COUNT(w);
    if (n >= MAX_GESTURE || step_has(w, note))
        return w;
    return (w & ~(3u << 24) & ~(0xFFu << (8 * n))) | (uint32_t)note << (8 * n) | (uint32_t)(n + 1) << 24;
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
    if (g_mode == MODE_CUR) {
        uint32_t w = g_step[g_cursor];
        int i, in_gesture = 0;
        for (i = 0; i < gesture_n; i++)
            in_gesture |= gesture[i] == note;
        if (!in_gesture && !step_has(w, note)) {
            if (STEP_COUNT(w) + gesture_n >= MAX_GESTURE)
                return;                              /* pasaría de 3: ni se escribe ni suena */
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
    if (!held_any() && gesture_n > 0 && (g_mode == MODE_CUR || (g_rec && !g_follow))) {
        uint32_t w = g_step[g_cursor];               /* al soltar la última: el acorde se suma al paso del cursor */
        int i;
        for (i = 0; i < gesture_n; i++)
            w = step_add(w, gesture[i]);
        g_step[g_cursor] = w;
    }
    if (!held_any())
        gesture_n = 0;
}

/* ---- DRM (DISENO.md 4.11): un sonido elegido y sus 16 pasos en las teclas blancas ---------------------- */
static int white_of(int key)                         /* la tecla blanca número 0..15 de izquierda a derecha; -1: es negra */
{
    int i, n = 0;
    if (KEY_BLACK >> key & 1u)
        return -1;
    for (i = 0; i < key; i++)
        n += !(KEY_BLACK >> i & 1u);
    return n;
}

static void drum_key(int key)
{
    int w = white_of(key);
    if (w < 0) {                                     /* negras: elige el sonido y lo toca, para oírlo */
        int d = 0, i;
        for (i = 0; i < key; i++)
            d += KEY_BLACK >> i & 1u;
        if (d < NDRUMS) {
            g_drum_sel = d;
            send_live(Q_DRUM | (unsigned)d);
        }
    } else                                           /* blancas: pone y quita */
        g_drum[w] = (uint8_t)(g_drum[w] ^ 1u << g_drum_sel);
}

void moine_key(int key, int down, int velocity)
{
    (void)velocity;                                  /* las teclas del FM-1 no tienen fuerza (DISENO.md 3) */
    if (key < 0 || key >= MOINE_NKEYS)
        return;
    if (down && (splash_dismiss() || ask))
        return;
    if (down && g_mode == MODE_DRM)
        drum_key(key);
    else if (down)
        note_down(key, NOTE_F3 + key + 12 * g_octave, 127);   /* se graba con la octava activa; sin fuerza: k = 1 */
    else
        note_up(key);
}

void moine_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
    uint8_t type = status & 0xF0u;                   /* cualquier canal */
    if (type == 0x90u && d2 > 0u && (splash_dismiss() || ask))
        return;
    if (type == 0x90u && d2 > 0u)
        note_down(32 + (d1 & 0x7F), d1 & 0x7F, d2 & 0x7F);
    else if (type == 0x80u || (type == 0x90u && d2 == 0u))
        note_up(32 + (d1 & 0x7F));
}

static void mode_set(int mode)
{
    if (g_page == PAGE_LFO && (g_mode == MODE_DRM || mode == MODE_DRM))
        g_page = PAGE_SOUND;                         /* la batería tiene otro LFO: no se cambia de uno a otro sin querer */
    g_mode = mode;
    rec_at = -1;                                     /* con REC pulsado: lo de un modo no sigue en el otro */
    rec_tape = 0;
    rec_fired = 1;
    g_erase = 0;
    if (g_mode == MODE_JAM)
        g_follow = 1;                                /* entrar en JAM: el cursor siempre sigue el tiempo, sin recordar
                                                      * cómo se dejó (Alberto, 27/12/2026); SEL lo fija mientras tanto */
    else
        g_rec = 0;                                   /* salir de JAM apaga su grabación */
    if (g_mode == MODE_DRM) {
        g_page = PAGE_SOUND;                         /* las ruedas, a la batería */
        gesture_n = 0;
    }
}

/* ---- botones (DISENO.md 6): Play/Stop, REC, JAM/CUR = SEQ, largo = EDIT, OCT- y OCT+ -------------- */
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
            /* CUR: un toque vacía el paso del cursor (Alberto, 28/12/2026). En marcha, si no llegó a borrar al paso;
             * parado, ya se vació al pulsar */
            if (g_mode == MODE_CUR && rec_at >= 0 && rec_tape && !rec_long)
                g_step[rec_at] = 0u;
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
    if (splash_dismiss() || ask)
        return;
    btn_held |= 1u << btn;
    switch (btn) {
    case MOINE_BTN_GLO:                              /* al soltar, el theme siguiente; mantenido, el metrónomo (moine_frame) */
        glo_down = 1;
        glo_fired = glo_long = glo_t0_ok = 0;
        break;
    case MOINE_BTN_HOME:                             /* siempre, a la pantalla del sonido (Alberto, 28/12/2026) */
        if (!(btn_held >> MOINE_BTN_SEL & 1u)) {
            g_page = PAGE_SOUND;
            if (g_mode == MODE_DRM)                  /* la batería también se deja: a JAM */
                mode_set(MODE_JAM);
        } else {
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
    case MOINE_BTN_REC:                              /* en CUR, vacía el paso del cursor: parado, al pulsar; en marcha, al soltar si
                                                      * fue un toque. Mantenido: en marcha borra al paso; en CUR y parado, 3 s */
        rec_tape = g_playing;
        rec_at = g_mode == MODE_CUR ? g_cursor : -1;
        if (g_mode == MODE_CUR && !g_playing)
            g_step[g_cursor] = 0u;
        rec_down = 1;                                /* mantenido: lo cuenta moine_frame desde su primer fotograma (el */
        rec_fired = rec_long = 0;                    /* reloj del port no se sabe aquí) */
        rec_t0_ok = 0;
        break;
    case MOINE_BTN_LFO:                              /* las ruedas mueven el LFO; otra vez, el sonido (Alberto, 28/12/2026). En DRM, el
                                                      * de la batería, y otra vez, la batería (Alberto, 30/12/2026) */
        g_page = g_page == PAGE_LFO ? PAGE_SOUND : PAGE_LFO;
        break;
    case MOINE_BTN_FX:                               /* las ruedas mueven los efectos (Alberto, 29/12/2026) */
        g_page = g_page == PAGE_FX ? PAGE_SOUND : PAGE_FX;
        break;
    case MOINE_BTN_SAVE:                             /* guarda al momento, sin preguntar (DISENO.md 1): lo hace el port */
        save_quiet = 0;
        save_pending = 1;
        break;
    case MOINE_BTN_SEQ:                              /* JAM -> CUR -> DRM -> JAM; el patrón sigue */
        mode_set((g_mode + 1) % NMODES);
        break;
    case MOINE_BTN_EDIT:                             /* el largo: 8 -> 16 -> 32 -> 8; no se borra nada */
        if (g_mode == MODE_DRM)
            break;                                   /* la batería siempre tiene 16, y el largo de la melodía no se ve aquí */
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

static void lfo_encoder(int enc, int d)              /* con el botón LFO: lo mismo que en el sonido, pero del LFO */
{
    int g = LFO_SEEN, k = KNOB_BASE + enc - MOINE_ENC_K1;
    switch (enc) {
    case MOINE_ENC_ALGO:                             /* la fase, de LFO_PHASE en LFO_PHASE grados: 360 es 0, da la vuelta */
        d = g_lfo_phase[g] / LFO_PHASE + d % (360 / LFO_PHASE) + 360 / LFO_PHASE;
        g_lfo_phase[g] = d % (360 / LFO_PHASE) * LFO_PHASE;
        break;
    case MOINE_ENC_SELECT:                           /* la subdivisión */
        g_lfo_div[g] = clampi(g_lfo_div[g] + d, 0, LFO_DIVS - 1);
        break;
    case MOINE_ENC_PRESET:
        g_lfo_shape[g] = clampi(g_lfo_shape[g] + LFO_SHAPE * d, 0, 100);
        break;
    case MOINE_ENC_K1: case MOINE_ENC_K2: case MOINE_ENC_K3: case MOINE_ENC_K4:
        g_lfo_amt[k] = clampi(g_lfo_amt[k] + LFO_AMT * d, 0, LFO_MAX);
        break;
    default:
        break;
    }
}

void moine_encoder(int enc, int detents)
{
    if (!detents)
        return;
    if (splash_dismiss())
        return;
    if (ask) {                                       /* la pregunta: KNOB4 hacia el lado del botón que se ve */
        if (ask == ASK_OPEN && enc == MOINE_ENC_K4) {
            ask = detents < 0 ? ASK_YES : ASK_NO;
            ask_t0_ok = 0;
        }
        return;
    }
    if (g_page == PAGE_LFO) {
        lfo_encoder(enc, detents);
        return;
    }
    if (enc >= MOINE_ENC_K1 && enc <= MOINE_ENC_K4 && g_page == PAGE_FX) {
        int k = enc - MOINE_ENC_K1;
        if (FX_READY(k))
            g_fx[k] = clampi(g_fx[k] + KNOB_STEP * detents, 0, 100);
        return;
    }
    switch (enc) {
    case MOINE_ENC_SELECT:
        g_bpm = clampi(g_bpm + detents, 40, 200);
        break;
    case MOINE_ENC_ALGO:
        g_swing = clampi(g_swing + detents, 0, 75);
        break;
    case MOINE_ENC_PRESET: {                         /* el cursor fijo: solo lo mueve esta rueda */
        int len = g_len;
        if (g_mode == MODE_DRM)
            break;                                   /* DRM: no hay cursor, los 16 pasos están en las teclas */
        if (g_mode == MODE_JAM && g_follow)
            break;                                   /* en JAM con el cursor en marcha, nada */
        g_cursor = ((g_cursor + detents) % len + len) % len;   /* da la vuelta */
        break;
    }
    case MOINE_ENC_K1: case MOINE_ENC_K2: case MOINE_ENC_K3: case MOINE_ENC_K4: {
        int k = KNOB_BASE + enc - MOINE_ENC_K1;      /* Materia, Golpe, Mano, Espacio; en DRM, los cuatro de la batería */
        int from;
        if (g_lfo_amt[k]) {                          /* con el LFO, la rueda mueve su centro; el vaivén espera, sin tocar */
            g_knob[k] = clampi(g_knob[k] + KNOB_STEP * detents, 0, 100);
            break;
        }
        from = moine_knob_now(k);                    /* desde donde suena: sin salto al tocarla */
        g_knob[k] = clampi(from + KNOB_STEP * detents, 0, 100);
        vaiven_touch(k, from);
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

void moine_lcd(int pct, int fps) { g_lcd = pct; g_fps = fps; }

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
 * de ese momento) se vacía antes de sonar; si mientras tanto se graba en el siguiente, se limpia antes
 * y no se vuelve a limpiar al llegar. */
static int next_clean;                               /* 1: el paso siguiente ya se limpió (borrando) en esta pasada */
static int erase_seen;                               /* el último g_erase visto */
static int skip_step = -1, skip_n, skip_note[MAX_GESTURE];

static int tape_on(void) { return g_follow && g_mode == MODE_JAM && g_playing && running; }
static int erasing(void) { return g_erase && g_playing && running; }   /* REC mantenido en marcha: borra por donde pasa */

/* El paso que viene. La batería da siempre vueltas de 16 (Alberto, 30/12/2026): con la melodía de 8, dos vueltas de melodía por cada
 * una suya; con 32, al revés. d: el suyo, que avanza a la vez. Si al cambiar el largo la melodía queda fuera, las dos al paso 1; si
 * pasa de 8 a 16 con la batería por su segunda mitad, la melodía sigue por la suya: el ritmo no da saltos */
static int advance(int h, int *d)
{
    int len = g_len, nd = (*d + 1) % DRUM_STEPS;
    if (h < 0 || h + 1 > len) {
        *d = 0;
        return 0;
    }
    *d = nd;
    h = h + 1 == len ? 0 : h + 1;
    return len >= DRUM_STEPS && h % DRUM_STEPS != nd ? nd : h;
}
static int next_of(int h) { int d = g_drum_head; return advance(h, &d); }

static void erase_at(int at)                         /* REC mantenido: en DRM, solo el sonido elegido; si no, las notas */
{
    if (g_mode == MODE_DRM)
        g_drum[g_drum_head] = (uint8_t)(g_drum[g_drum_head] & ~(1u << g_drum_sel));
    else
        g_step[at] = 0u;
}

static void tape_clean_next(void)
{
    int nx = next_of(g_head);
    if (next_clean)
        return;
    g_step[nx] = 0u;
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
    nw = step_add(w, note);
    if (nw == w)
        return;                                      /* ya estaba, o el paso está lleno */
    g_step[at] = nw;
    if (at != h) {
        if (skip_step != at)
            skip_n = 0;
        skip_step = at;
        if (skip_n < MAX_GESTURE)
            skip_note[skip_n++] = note;
    }
}

/* ---- el metrónomo: un golpe seco, sin nota (Alberto, 27/12/2026: que no empuje a ninguna tonalidad). Un soplo de ruido
 * muy corto, con los graves y los agudos recortados; siempre el mismo, y solo cambia la fuerza: el primero del compás, más
 * fuerte; las demás negras, más suaves. Por debajo de METRO_SLOW BPM, también las corcheas, más flojas aún: con las negras
 * tan separadas cuesta mantener el tempo. No gasta ninguna voz. Lo llevan los pasos del patrón (el swing no lo mueve: solo
 * retrasa las semicorcheas pares): con el patrón parado, callado (Alberto, 27/12/2026). Pasa por MASTER y no se graba. */
#define METRO_SLOW 80
#define METRO_1 0.68f                                /* la fuerza: el primero del compás, */
#define METRO_2 0.45f                                /* las demás negras */
#define METRO_3 0.22f                                /* y las corcheas */
#define METRO_TAU 0.009f                             /* lo que tarda en apagarse, en segundos */
#define METRO_LOW 500.0f                             /* lo que queda del ruido: de METRO_LOW a METRO_HIGH Hz */
#define METRO_HIGH 3200.0f
static float metro_env, metro_decay, metro_kh, metro_kl, metro_h, metro_l;
static uint32_t metro_noise;

static void metro_hit(int n)                         /* n: la corchea del compás, 0..7 */
{
    float sr = (float)sample_rate_u;
    if ((n & 1) && g_bpm >= METRO_SLOW)
        return;
    metro_env = n == 0 ? METRO_1 : n & 1 ? METRO_3 : METRO_2;
    metro_decay = m_expf(-1.0f / (METRO_TAU * sr));
    metro_kh = 1.0f - m_expf(-2.0f * M_PI_F * METRO_HIGH / sr);
    metro_kl = 1.0f - m_expf(-2.0f * M_PI_F * METRO_LOW / sr);
    metro_h = metro_l = 0.0f;
    metro_noise = 0x2545F491u;                       /* siempre el mismo ruido: todos los golpes suenan igual */
}

static void metro_render(float *l, float *r, uint32_t n)
{
    uint32_t i;
    if (metro_env <= 0.0f)
        return;
    for (i = 0; i < n; i++) {
        float y;
        metro_noise = metro_noise * 1664525u + 1013904223u;
        metro_h += metro_kh * ((float)(int32_t)metro_noise * (1.0f / 2147483648.0f) - metro_h);
        metro_l += metro_kl * (metro_h - metro_l);
        y = (metro_h - metro_l) * metro_env;
        metro_env *= metro_decay;
        l[i] += y;
        r[i] += y;
    }
    if (metro_env < 0.00005f)
        metro_env = 0.0f;
}

static void seq_audio_reset(void)
{
    metro_env = 0.0f;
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
    int head = g_head, dh = g_drum_head, i, n;
    uint32_t w;
    float t = (float)sample_rate_u * 15.0f / (float)g_bpm, d = (float)g_swing * (0.55f / 100.0f);
    head = advance(head, &dh);
    if (!running) {
        head = dh = 0;
        running = 1;
    }
    g_head = head;
    g_drum_head = dh;
    if (g_metro && !(head & 1))
        metro_hit(head >> 1 & 7);
    lfo_step(head);
    vaiven_step(head);                               /* antes de golpear sus notas */
    if (erasing() && !next_clean)                    /* borrando: el paso al que llega, vacío */
        erase_at(head);
    next_clean = 0;
    for (i = 0; i < NDRUMS; i++)
        if (g_drum[dh] >> i & 1u)
            drums_hit(i);
    w = g_step[head];
    n = STEP_COUNT(w);
    for (i = 0; i < n; i++) {
        int note = STEP_NOTE(w, i), k, skip = 0;
        if (head == skip_step)
            for (k = 0; k < skip_n; k++)
                skip |= skip_note[k] == note;        /* recién grabada: ya la estás tocando */
        if (!skip && voices_play(note, 0))
            anim_push(note, 127, A_SEQ);                    /* el patrón no guarda velocidad (DISENO.md 4.1): k = 1 */
    }
    if (head == skip_step)
        skip_step = -1;
    step_len = (head & 1) ? t * (1.0f - d) : t * (1.0f + d);
    step_left += step_len;
}

/* El volumen de salida (Alberto, 27/12/2026: con cascos sonaba altísimo y había que tener MASTER casi a cero). El port da el
 * cuadrado de la posición de MASTER; aquí se eleva otra vez al cuadrado (la parte baja sube mucho más despacio: sitio para
 * ajustar con cascos) y el tope baja 5 dB (8 al principio; 3 más, Alberto, 28/12/2026). */
#define OUT_LEVEL 0.565f

void moine_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    float g = (float)gain_q12 * (1.0f / 4096.0f), gain = g * g * OUT_LEVEL;
    vaiven_listen();
    /* lo que llega del bucle: notas en directo y el pánico */
    while (q_read != q_write) {
        unsigned ev = queue[q_read % QN];
        q_read = q_read + 1u;
        if (ev == Q_SILENCE) {
            voices_silence();
            drums_silence();
        } else if (ev & Q_OFF)
            voices_release((int)(ev & 0x7Fu));
        else if (ev & Q_DRUM)
            drums_hit((int)(ev & 3u));
        else {
            if (tape_on() && g_rec)
                tape_record((int)(ev & 0x7Fu));      /* JAM grabando con el cursor en marcha */
            if (voices_play((int)(ev & 0x7Fu), 1))   /* sin voz libre, corta la que empezó antes */
                anim_push((int)(ev & 0x7Fu), (int)(ev >> Q_VEL & 0x7Fu), 0u);
        }
    }
    /* Play y Stop */
    if (g_play_seq != play_seen) {                   /* Play: desde el paso 1, ya */
        play_seen = g_play_seq;
        if (running)
            vaiven_stop();                           /* (Stop y Play en el mismo bloque) */
        running = 0;
        lfo_play();
        step_left = 0.0f;
        next_clean = 0;
        skip_step = -1;
    }
    if (g_erase != erase_seen) {                     /* empieza a borrar: el paso de ese momento, ya */
        erase_seen = g_erase;
        int at = g_head;
        if (erasing() && at >= 0 && at < g_len)
            erase_at(at);
    }
    if (reset_req)
        g_playing = 0;
    if (!g_playing && running) {                     /* Stop: las colas siguen solas */
        running = 0;
        g_head = g_drum_head = -1;
        vaiven_stop();
    }
    if (reset_req) {                                 /* reiniciar: silencio y el estado de partida */
        voices_silence();
        drums_silence();
        default_sound();
        reset_req = 0;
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
            if (g_head >= 0 && step_len > 0.0f)
                vaiven_glide(g_head, next_of(g_head), m_clampf(1.0f - step_left / step_len, 0.0f, 1.0f));
            step_left -= (float)m;
        }
        lfo_move(m);
        for (i = 0; i < m; i++)
            left[i] = right[i] = 0.0f;
        voices_render(left, right, work, m);
        drums_render(left, right, m);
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

/* "yes": el audio ya ha borrado lo suyo. Queda el panel, el theme (azul) y lo guardado: se escribe encima el estado de partida,
 * para que al volver a encender no vuelva nada de antes */
static void reset_finish(uint32_t ms)
{
    default_panel();
    g_theme = THEME_DEFAULT;
    theme_changed = theme_t0_ok = 1;                 /* a guardar ya */
    theme_t0 = ms - THEME_SAVE_MS;
    save_pending = save_quiet = 1;
    ask = ASK_NONE;
    scene_init(ms);
    drawn = 0;
}

int moine_frame(uint32_t ms)
{
    int scene;
    while (a_read != a_write) {                      /* las notas que empezaron a sonar: play() */
        unsigned ev = anim_q[a_read % QN];
        a_read = a_read + 1u;
        scene_play((int)(ev & 0x7Fu), (int)(ev >> 7 & 0x7Fu), ms);
        if (ev & A_SEQ)
            key_light((int)(ev & 0x7Fu), ms);
    }
    now_ms = ms;
    if (rec_down && !rec_t0_ok) {
        rec_t0 = ms;
        rec_t0_ok = 1;
    }
    if (rec_down && (int32_t)(ms - rec_t0) >= (int32_t)REC_ERASE_MS)
        rec_long = 1;                                /* ya no es un toque */
    g_erase = rec_down && rec_long && rec_tape;     /* en marcha, en los dos modos, borra al paso (audio) */
    if (rec_down && !rec_fired && g_mode == MODE_DRM && !rec_tape && (int32_t)(ms - rec_t0) >= (int32_t)REC_CLEAR_MS) {
        int i;                                       /* DRM, parado: lo mismo con la batería; las notas, igual */
        for (i = 0; i < DRUM_STEPS; i++)
            g_drum[i] = 0u;
        rec_fired = 1;
    }
    if (rec_down && !rec_fired && g_mode == MODE_CUR && !rec_tape && (int32_t)(ms - rec_t0) >= (int32_t)REC_CLEAR_MS) {
        int i;                                       /* CUR, parado: REC mantenido 3 s, los 32 pasos, sin mensaje
                                                      * (DISENO.md 4.5). Largo, tempo, swing, sonido y lo guardado, igual */
        for (i = 0; i < SEQ_STEPS; i++)
            g_step[i] = 0u;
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
    if (glo_down && glo_fired && !glo_long && ms - glo_t0 >= GLO_RESET_MS) {
        glo_long = 1;
        g_metro = !g_metro;                          /* a los 0,5 s cambió el metrónomo: como estaba */
        ask = ASK_OPEN;
        ask_shown = 2;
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
    if (ask) {
        scene_draw(ms, 0);                           /* lo demás sigue por debajo */
        if ((ask == ASK_YES || ask == ASK_NO) && !ask_t0_ok) {
            ask_t0 = ms;
            ask_t0_ok = 1;
        }
        if (ask == ASK_NO && ms - ask_t0 >= ASK_LIT_MS) {
            ask = ASK_NONE;
            drawn = 0;
        } else if (ask == ASK_YES && ms - ask_t0 >= ASK_LIT_MS) {
            ask = ASK_RESET;
            reset_req = 1;
        } else if (ask == ASK_RESET && !reset_req)
            reset_finish(ms);
    }
    if (ask) {
        int sel = ask == ASK_OPEN ? 0 : ask == ASK_NO ? 1 : -1;
        if (sel == ask_shown)
            return 0;
        ask_shown = sel;
        dl_ask(sel);
        dirty_y0 = 0;
        dirty_y1 = MOINE_H - 1;
        return 1;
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

/* DRM (Alberto, 29/12/2026): los golpes del sonido elegido, encendidos; el principio de cada tiempo (1, 5, 9, 13), tenue, para
 * no perderse entre las blancas. El cabezal pasa encendido, y tenue por encima de un golpe. En las negras, el sonido elegido
 * encendido y los otros tres tenues */
static void drum_leds(uint32_t *on, uint32_t *dim)
{
    int k, w = 0, b = 0;
    *on = *dim = 0u;
    for (k = 0; k < MOINE_NKEYS; k++) {
        int hit, head;
        if (KEY_BLACK >> k & 1u) {
            if (b < NDRUMS)
                *(b == g_drum_sel ? on : dim) |= 1u << k;
            b++;
            continue;
        }
        hit = g_drum[w] >> g_drum_sel & 1;
        head = g_drum_head == w;
        if (hit != head)
            *on |= 1u << k;
        else if (hit || w % 4 == 0)
            *dim |= 1u << k;
        w++;
    }
}
uint32_t moine_key_dim(void)
{
    uint32_t on, dim = 0u;
    if (g_mode == MODE_DRM && !splash_on && !ask)
        drum_leds(&on, &dim);
    return dim;
}

uint32_t moine_key_leds(void)                        /* las notas que toca el patrón (key_light); en DRM, sus pasos */
{
    uint32_t m = 0u, dim;
    int k;
    if (g_mode == MODE_DRM && !splash_on && !ask) {
        drum_leds(&m, &dim);
        return m;
    }
    for (k = 0; k < MOINE_NKEYS; k++) {
        if (key_lit[k] && (int32_t)(now_ms - key_lit[k]) >= 0)
            key_lit[k] = 0u;
        if (key_lit[k])
            m |= 1u << k;
    }
    return m;
}
uint32_t moine_button_leds(void)                     /* PLAY mientras suena el patrón; REC, grabando; GLO, el metrónomo */
{
    return (g_playing ? 1u << MOINE_BTN_PLAY : 0u) | (g_rec ? 1u << MOINE_BTN_REC : 0u) |
           (g_page == PAGE_LFO ? 1u << MOINE_BTN_LFO : 0u) | (g_page == PAGE_FX ? 1u << MOINE_BTN_FX : 0u) |
           (g_metro ? 1u << MOINE_BTN_GLO : 0u);
}
const char *moine_toast_now(void) { return g_toast_until ? g_toast : ""; }
int moine_saved_now(void) { return g_saved_until != 0; }
int moine_rec(void) { return g_rec; }
int moine_metro(void) { return g_metro; }
int moine_asking(void) { return ask; }
int moine_knob_range(int k, int *lo, int *hi) { return k >= 0 && k < NALL && (lfo_range(k, lo, hi) || vaiven_range(k, lo, hi)); }
int moine_page(void) { return g_page; }
int moine_fx(int k) { return k >= 0 && k < NFX ? g_fx[k] : -1; }
int moine_drum_knob(int d) { return d >= 0 && d < NDRUMS ? g_drum_knob[d] : -1; }
int moine_drum_sel(void) { return g_drum_sel; }
int moine_drum_step(int step) { return step >= 1 && step <= DRUM_STEPS ? g_drum[step - 1] : 0; }
int moine_drum_head(void) { return g_drum_head + 1; }
int moine_lfo(int k) { return k >= 0 && k < NALL ? g_lfo_amt[k] : -1; }
int moine_lfo_shape(void) { return g_lfo_shape[LFO_SEEN]; }
int moine_lfo_div(void) { return g_lfo_div[LFO_SEEN]; }
int moine_lfo_phase(void) { return g_lfo_phase[LFO_SEEN]; }
int moine_follow(void) { return g_follow; }
int moine_cursor_view(void) { return cursor_view() + 1; }

/* ---- para pruebas y simuladores ------------------------------------------------------------------ */
int moine_volume(void) { return volume; }
int moine_knob_now(int k) { return k >= 0 && k < NALL ? (int)(knob_now(k) + 0.5f) : -1; }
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
 *   12.. los 32 pasos, 4 bytes cada uno (la palabra del paso, el byte bajo primero). La versión 1 también se carga.
 *   140.. el vaivén de cada rueda (vaiven.c): 32 bytes con signo, uno por paso, para Materia, Golpe, Mano y Espacio.
 *   268.. el LFO: la cantidad de cada rueda (0..50), la forma (0 seno..100 cuadrado), la subdivisión (0..8) y la fase (en decenas de grado).
 *   275.. los efectos (4), las ruedas de la batería (4) y su patrón (32 pasos, un bit por sonido). Hasta la versión 6 (275 bytes), sin eso.
 *   Desde la versión 8, el patrón de la batería son 16 pasos (283..298), y detrás el vaivén de sus cuatro ruedas (299.., 16 bytes con
 *   signo cada una) y su LFO (363.., 7 bytes, como el del sonido). De la versión 7 (315 bytes, 32 pasos) valen los 16 primeros.
 *   En la versión 5 (la v1.11) la forma empezaba en la rampa: 66 era el seno; se convierte. La versión 4 (268 bytes) no lo lleva. La versión 3 (172 bytes) solo lleva el de Mano; las anteriores (140), ninguno. Todas se siguen cargando. */
#define SAVE_V6_BYTES 275u
#define SAVE_DRV 299u                                /* el vaivén de la batería, */
#define SAVE_DRL 363u                                /* y su LFO */
#define SAVE_V7_BYTES 315u
#define SAVE_VERSION 8u                              /* v2: las capas (bit 7); v3: el vaivén de Mano; v4: el de las cuatro; v5: el LFO; v6: su forma, de seno a cuadrado; v7: los efectos y la batería; v8: su vaivén y su LFO */
#define SAVE_V2_BYTES 140u
#define SAVE_V3_BYTES 172u
#define SAVE_V4_BYTES 268u

int moine_save_pending(void)
{
    int p = save_pending;
    save_pending = 0;
    return p;
}

uint32_t moine_save_get(uint8_t *dst)
{
    int i, k;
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
        for (k = 0; k < NKNOBS; k++)
            dst[SAVE_V2_BYTES + SEQ_STEPS * k + i] = (uint8_t)vaiven_get(k, i);
    }
    for (i = 0; i < NKNOBS; i++)
        dst[SAVE_V4_BYTES + (uint32_t)i] = (uint8_t)g_lfo_amt[i];
    for (i = 0; i < NDRUMS; i++)
        dst[SAVE_DRL + (uint32_t)i] = (uint8_t)g_lfo_amt[NKNOBS + i];
    for (i = 0; i < NLFOS; i++) {
        uint32_t at = (i == LFO_DRUMS ? SAVE_DRL : SAVE_V4_BYTES) + 4u;
        dst[at] = (uint8_t)g_lfo_shape[i];
        dst[at + 1u] = (uint8_t)g_lfo_div[i];
        dst[at + 2u] = (uint8_t)(g_lfo_phase[i] / 10);
    }
    for (i = 0; i < NFX; i++)
        dst[SAVE_V6_BYTES + (uint32_t)i] = (uint8_t)g_fx[i];
    for (i = 0; i < NDRUMS; i++)
        dst[SAVE_V6_BYTES + 4u + (uint32_t)i] = (uint8_t)g_drum_knob[i];
    for (i = 0; i < DRUM_STEPS; i++) {
        dst[SAVE_V6_BYTES + 8u + (uint32_t)i] = g_drum[i];
        for (k = 0; k < NDRUMS; k++)
            dst[SAVE_DRV + (uint32_t)(DRUM_STEPS * k + i)] = (uint8_t)vaiven_get(NKNOBS + k, i);
    }
    return MOINE_SAVE_BYTES;
}

void moine_saved(int ok)                             /* el port ya lo guardó (ok = 1): "SAVED" */
{
    if (ok && !save_quiet)
        g_saved_until = (now_ms + SAVED_MS) | 1u;    /* (nunca 0) */
    save_quiet = 0;
}

int moine_load(const uint8_t *src, uint32_t n)        /* 0: cargado; -1: no vale (todo sigue como al encender) */
{
    uint32_t step[SEQ_STEPS];
    int i, k, len, bpm, sw, k0, k1;                  /* k0..k1 - 1: las ruedas con vaivén en el registro */
    if (!src || n < SAVE_V2_BYTES || src[0] != 'M' || src[1] != 'O' || src[2] != 'I' || src[3] != 'N' ||
        src[4] < 1u || src[4] > SAVE_VERSION || (src[4] == 3u && n < SAVE_V3_BYTES) ||
        (src[4] == 4u && n < SAVE_V4_BYTES) ||
        ((src[4] == 5u || src[4] == 6u) && n < SAVE_V6_BYTES) || (src[4] == 7u && n < SAVE_V7_BYTES) ||
        (src[4] >= 8u && n < MOINE_SAVE_BYTES))
        return -1;
    k0 = src[4] == 3u ? K_MANO : 0;
    k1 = src[4] >= 4u ? NKNOBS : src[4] == 3u ? K_MANO + 1 : 0;
    len = src[5]; bpm = src[6]; sw = src[7];
    if ((len != 8 && len != 16 && len != 32) || bpm < 40 || bpm > 200 || sw > 75)
        return -1;
    for (i = 0; i < NKNOBS; i++)
        if (src[8 + i] > 100 || (src[4] >= 5u && src[SAVE_V4_BYTES + (uint32_t)i] > LFO_MAX))
            return -1;
    if (src[4] >= 5u && (src[SAVE_V4_BYTES + 4u] > 100 || src[SAVE_V4_BYTES + 5u] >= LFO_DIVS || src[SAVE_V4_BYTES + 6u] >= 36))
        return -1;
    if (src[4] >= 7u) {
        for (i = 0; i < NFX + NDRUMS; i++)
            if (src[SAVE_V6_BYTES + (uint32_t)i] > 100)
                return -1;
        for (i = 0; i < DRUM_STEPS; i++)
            if (src[SAVE_V6_BYTES + 8u + (uint32_t)i] >> NDRUMS)
                return -1;
    }
    if (src[4] >= 8u) {
        for (i = 0; i < DRUM_STEPS * NDRUMS; i++) {
            int d = (int8_t)src[SAVE_DRV + (uint32_t)i];
            if (d > 100 || d < -100)
                return -1;
        }
        for (i = 0; i < NDRUMS; i++)
            if (src[SAVE_DRL + (uint32_t)i] > LFO_MAX)
                return -1;
        if (src[SAVE_DRL + 4u] > 100 || src[SAVE_DRL + 5u] >= LFO_DIVS || src[SAVE_DRL + 6u] >= 36)
            return -1;
    }
    for (i = 0; i < SEQ_STEPS; i++) {
        uint32_t w = (uint32_t)src[12 + 4 * i] | (uint32_t)src[13 + 4 * i] << 8 | (uint32_t)src[14 + 4 * i] << 16 |
                     (uint32_t)src[15 + 4 * i] << 24;
        if (w & ~(src[4] == 1u ? 0x037F7F7Fu : 0x03FFFFFFu))   /* 3 notas (7 bits + su capa) y cuántas (0..3) */
            return -1;
        step[i] = w & 0x037F7F7Fu;                   /* (antes de la v1.12, el bit 7 decía la capa: ya no hay) */
        for (k = k0; k < k1; k++) {
            int d = (int8_t)src[SAVE_V2_BYTES + (uint32_t)(SEQ_STEPS * (k - k0) + i)];
            if (d > 100 || d < -100)
                return -1;
        }
    }
    for (i = 0; i < SEQ_STEPS; i++)
        g_step[i] = step[i];
    g_len = len; g_bpm = bpm; g_swing = sw;
    for (i = 0; i < NKNOBS; i++)
        g_knob[i] = src[8 + i];
    vaiven_clear();
    for (k = k0; k < k1; k++)
        for (i = 0; i < SEQ_STEPS; i++)
            vaiven_set(k, i, (int8_t)src[SAVE_V2_BYTES + (uint32_t)(SEQ_STEPS * (k - k0) + i)]);
    lfo_default(0.0f);                               /* lo guardado antes de la v1.11: sin LFO */
    if (src[4] >= 5u) {
        for (i = 0; i < NKNOBS; i++)
            g_lfo_amt[i] = src[SAVE_V4_BYTES + (uint32_t)i];
        g_lfo_shape[LFO_SOUND] = src[SAVE_V4_BYTES + 4u];
        if (src[4] == 5u)
            g_lfo_shape[LFO_SOUND] = g_lfo_shape[LFO_SOUND] <= 66 ? 0 : (g_lfo_shape[LFO_SOUND] - 66) * 100 / 34;
        g_lfo_div[LFO_SOUND] = src[SAVE_V4_BYTES + 5u];
        g_lfo_phase[LFO_SOUND] = src[SAVE_V4_BYTES + 6u] * 10;
    }
    drums_default();                                 /* lo guardado antes de la v1.13: sin batería ni efectos */
    for (i = 0; i < NFX; i++)
        g_fx[i] = src[4] >= 7u ? src[SAVE_V6_BYTES + (uint32_t)i] : 0;
    if (src[4] >= 7u) {
        for (i = 0; i < NDRUMS; i++)
            g_drum_knob[i] = src[SAVE_V6_BYTES + 4u + (uint32_t)i];
        for (i = 0; i < DRUM_STEPS; i++)
            g_drum[i] = src[SAVE_V6_BYTES + 8u + (uint32_t)i];
    }
    if (src[4] >= 8u) {
        for (k = 0; k < NDRUMS; k++) {
            g_lfo_amt[NKNOBS + k] = src[SAVE_DRL + (uint32_t)k];
            for (i = 0; i < DRUM_STEPS; i++)
                vaiven_set(NKNOBS + k, i, (int8_t)src[SAVE_DRV + (uint32_t)(DRUM_STEPS * k + i)]);
        }
        g_lfo_shape[LFO_DRUMS] = src[SAVE_DRL + 4u];
        g_lfo_div[LFO_DRUMS] = src[SAVE_DRL + 5u];
        g_lfo_phase[LFO_DRUMS] = src[SAVE_DRL + 6u] * 10;
    }
    scene_init(now_ms);                              /* la animación, con el sonido cargado desde el principio */
    drawn = 0;
    return 0;
}
