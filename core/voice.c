/* Moine: las voces (docs/DISENO.md 2, 4.7 y 5.1). Plaits excita; Rings es el objeto que resuena.
 *
 * Cada voz: lo que excita (el ruido filtrado de Plaits, afinado a la nota, con su envolvente: golpe o roce,
 * más el pulso de Rings para el chasquido del golpe seco) hace sonar su resonador modal de Rings. Un único
 * Particle noise de Plaits suelta chispas en las colas, que pasan por los mismos resonadores (afinadas).
 * Las cuatro ruedas de sonido se leen al golpear cada nota: el patrón guarda notas, no el sonido.
 * 3 voces para el patrón y el directo juntos (4.7). Una voz gasta solo mientras suena.
 * Estéreo (2): como Rings, los parciales impares (con el fundamental) a un lado y los pares al otro.
 * Una voz que se corta para otra nota no se calla de golpe: lo que sonaba pasa a una voz fantasma que se
 * apaga en FADE_MS (2 y 4.7). La misma nota otra vez vuelve a golpear su voz, sin cortar la resonancia.
 * Notas vivas (2): mientras una nota suena, su resonador se reajusta cada LIVE_MS con las ruedas de ahora,
 * acercándose a ellas poco a poco (LIVE_SMOOTH_MS), y su brillo cae despacio durante la cola.
 * Todo esto corre en el audio: el bucle principal le habla por la cola de moine.c.
 * Las partes de Rings y Plaits: Copyright 2015-2016 Emilie Gillet, licencia MIT (rings.h, plaits.h). */
#include "internal.h"
#include "rings.h"
#include "plaits.h"

#define VOICE_MODES 16                               /* los de Rings con 3 voces (64 / 3 - 4, en tandas de 4) */
#define OUT_GAIN 1.6f                                /* el nivel de una voz; los acordes, al limitador */
#define NOISE_GAIN 0.6f                              /* el ruido de Plaits frente al pulso de Rings */
#define SPARK_GAIN 0.35f                             /* las chispas, frente al nivel de la cola */
#define STEREO_WIDTH 0.5f                            /* 0: mono; 1: impares solo a la izquierda, pares solo a la
                                                      * derecha (el fundamental, solo por un lado) */
#define LIVE_MS 20.0f                                /* cada cuánto se reajusta el resonador de una nota que suena */
#ifndef LIVE_SMOOTH_MS
#define LIVE_SMOOTH_MS 60.0f                         /* lo que tarda en llegar a un valor nuevo de rueda (sin escalones) */
#endif
#define TAIL_BRIGHT 0.6f                             /* el brillo al final de la cola, frente al del golpe */
#ifndef FADE_MS
#define FADE_MS 4.0f                                 /* lo que tarda en callarse una voz cortada (sin clic) */
#endif

enum { ENV_OFF, ENV_ATTACK, ENV_DECAY, ENV_RELEASE };

typedef struct {
    rings_resonator_t res;
    plaits_noise_t noise;                            /* Plaits Filtered noise: lo que excita */
    rings_svf_t click;                               /* el pulso de Rings (el chasquido del golpe seco) */
    float pulse;                                     /* su fuerza al golpear (0: sin chasquido) */
    int click_on;
    /* la envolvente de la excitación: sube (Golpe), baja hacia el roce (Aliento), se suelta */
    int stage;
    float env, att_inc, dec_c, sustain, rel_c;
    int32_t hold;                                    /* muestras de roce que quedan (notas del patrón); -1 en directo */
    float level;                                     /* el nivel reciente de la voz */
    float tail, tail_c;                              /* la cola esperada (1 al golpear, baja sola): las chispas */
    float gain, gain_now;                            /* el volumen de la voz (igualado por material): al que va, y
                                                      * el de ahora (se acerca muestra a muestra) */
    /* notas vivas: lo que sale de las ruedas, suavizado (sm_*), y el azar de Inquietud de esta nota */
    float sm_structure, sm_bright, sm_damping, sm_position, sm_level;
    float rnd_freq, rnd_structure;
    int note;                                        /* la nota MIDI que suena (-1: ninguna) */
    int live;                                        /* 1: la tocas en directo; 0: es del patrón */
    int awake, strike;                               /* suena / golpear en este bloque */
    uint32_t age;                                    /* cuándo se golpeó (más alto = más nuevo) */
} voice_t;

static voice_t voice[NVOICES];
typedef struct {                                     /* lo que sonaba en una voz cortada, mientras se apaga */
    rings_resonator_t res;
    float gain;                                      /* el volumen de la voz */
    int32_t left, total;                             /* muestras que le quedan (0: libre), de cuántas */
} ghost_t;
static ghost_t ghost[NVOICES];
static plaits_particle_t sparks;
static float sample_rate = 44100.0f;
static uint32_t clock_age;
static float live_left;                              /* muestras hasta el próximo reajuste de las notas vivas */
static float spark_buf[256];

static float semitones_to_ratio(float s) { return m_exp2f(s * (1.0f / 12.0f)); }
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static float m_log2f(float x)                        /* log2 sin libc (error ~1e-3: para ajustes, no audio) */
{
    union { float f; uint32_t u; } v;
    float e, m;
    v.f = x;
    e = (float)((int32_t)(v.u >> 23 & 255u) - 127);
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;         /* la mantisa, 1..2 */
    m = v.f;
    return e + (-1.7417939f + (2.8212026f + (-1.4699568f + (0.44717955f - 0.056570851f * m) * m) * m) * m);
}
static float coef(float seconds)                     /* un filtro de un polo que tarda "seconds" (constante de tiempo) */
{
    return 1.0f - m_expf(-1.0f / (seconds * sample_rate + 1.0f));
}

void voices_init(uint32_t sr)
{
    int v;
    sample_rate = (float)sr;
    clock_age = 0;
    live_left = 0.0f;
    plaits_particle_init(&sparks);
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        rings_resonator_init(&p->res);
        rings_resonator_set_resolution(&p->res, VOICE_MODES);
        rings_svf_init(&p->noise.bp);
        p->noise.gain = 0.0f;
        rings_svf_init(&p->click);
        p->stage = ENV_OFF;
        p->env = p->level = 0.0f;
        p->note = -1;
        p->live = p->awake = p->strike = p->click_on = 0;
        p->age = 0;
        ghost[v].left = 0;
    }
}

/* una voz que suena se corta para otra nota: lo que suena pasa a una voz fantasma que se apaga en FADE_MS, y la
 * voz empieza la nota nueva desde el silencio. Si todas las fantasmas están ocupadas, la que menos le queda. */
static void cut(voice_t *p)
{
    ghost_t *g = &ghost[0];
    int k;
    if (!p->awake)
        return;
    for (k = 1; k < NVOICES; k++)
        if (ghost[k].left < g->left)
            g = &ghost[k];
    rings_resonator_copy(&g->res, &p->res);
    g->gain = p->gain;
    g->total = g->left = (int32_t)(FADE_MS * 0.001f * sample_rate);
    rings_resonator_clear(&p->res);
    p->click.s1 = p->click.s2 = 0.0f;
    p->env = 0.0f;
}

/* ¿la tecla de esta voz sigue pulsada? (en directo, antes de soltarla) */
static int held(const voice_t *p) { return p->live && (p->stage == ENV_ATTACK || p->stage == ENV_DECAY); }

/* las cuatro ruedas (DISENO.md 5.1), ahora, convertidas en el sonido de una nota: lo que el resonador busca */
typedef struct { float structure, bright, damping, position, level, dur_mul; } target_t;

static void targets(const voice_t *p, target_t *t)
{
    float m = (float)g_knob[K_MATERIA] * 0.01f, g = (float)g_knob[K_GOLPE] * 0.01f;
    float a = (float)g_knob[K_ALIENTO] * 0.01f, q = (float)g_knob[K_INQUIETUD] * 0.01f;
    /* Materia: madera -> metal -> cristal (Structure y Brightness de bajo a alto; la duración, x0,6 / x1,6 / x1,2) */
    if (m < 0.5f) {
        t->structure = lerp(0.18f, 0.58f, 2.0f * m);
        t->bright = lerp(0.30f, 0.55f, 2.0f * m);
        t->dur_mul = lerp(0.6f, 1.6f, 2.0f * m);
        t->level = lerp(2.5f, 1.0f, 2.0f * m);      /* la madera, oscura, suena más floja: se iguala */
    } else {
        t->structure = lerp(0.58f, 0.78f, 2.0f * m - 1.0f);
        t->bright = lerp(0.55f, 0.75f, 2.0f * m - 1.0f);
        t->dur_mul = lerp(1.6f, 1.2f, 2.0f * m - 1.0f);
        t->level = lerp(1.0f, 0.9f, 2.0f * m - 1.0f);
    }
    /* Golpe: Position del centro (redondo) al borde (fino); Brightness baja con la entrada suave, sube con el seco */
    t->position = lerp(0.5f, 0.12f, g);
    t->bright += (g - 0.5f) * 0.16f;
    /* Aliento: Damping de corto a largo (por la duración del material: 4 décadas en 0..1); abajo, más seco */
    /* (en Do4, a -60 dB: abajo ~0,15 s; la partida ~1 s; arriba, tras soltar, unos segundos) */
    t->damping = 0.31f + 0.25f * m_sqrtf(a) + m_log2f(t->dur_mul) * (0.30103f / 4.0f);
    t->bright -= 0.1f * (1.0f - m_clampf(a / 0.4f, 0.0f, 1.0f));
    /* Inquietud: pequeñas variaciones en cada nota (el azar se sortea al golpear; la rueda dice cuánto) */
    t->structure += p->rnd_structure * q * 0.04f;
}

/* el resonador de la voz con lo suavizado; el brillo cae durante la cola (tail: de 1 al golpear hacia 0) */
static void apply(voice_t *p)
{
    float q = (float)g_knob[K_INQUIETUD] * 0.01f;
    float bright = m_clampf(p->sm_bright * (TAIL_BRIGHT + (1.0f - TAIL_BRIGHT) * p->tail), 0.05f, 0.95f);
    int32_t i;
    p->res.frequency = 440.0f * semitones_to_ratio((float)p->note - 69.0f + p->rnd_freq * q * 0.08f) / sample_rate;
    p->res.structure = m_clampf(p->sm_structure, 0.0f, 0.99f);
    p->res.brightness = bright * bright;             /* (Rings le pasa el brillo al cuadrado) */
    p->res.damping = m_clampf(p->sm_damping, 0.0f, 0.995f);
    p->res.position = p->sm_position;
    rings_resonator_update(&p->res);
    for (i = p->res.num_modes; i < p->res.resolution; i++)
        p->res.s1[i] = p->res.s2[i] = 0.0f;          /* modos que dejan de calcularse: sin restos si vuelven */
    p->gain = OUT_GAIN * p->sm_level;
    p->tail_c = coef(0.05f * m_exp2f(8.0f * p->res.damping));   /* lo que tarda la cola, con la duración de ahora */
}

/* golpear la voz con una nota: las cuatro ruedas, ahora, dan el sonido de partida de la nota */
static void strike(voice_t *p, int note, int live)
{
    float g = (float)g_knob[K_GOLPE] * 0.01f, a = (float)g_knob[K_ALIENTO] * 0.01f;
    float freq, fc, nf, nq, roce, bright;
    target_t t;
    int fresh = !p->awake || p->note != note;        /* desde el silencio o cortada: sin nada que suavizar */
    if (fresh) {
        p->rnd_freq = 2.0f * plaits_random_float() - 1.0f;
        p->rnd_structure = 2.0f * plaits_random_float() - 1.0f;
    }
    p->note = note;
    targets(p, &t);
    p->sm_structure = t.structure;                   /* el golpe toma las ruedas tal como están */
    p->sm_bright = t.bright;
    p->sm_damping = t.damping;
    p->sm_position = t.position;
    p->sm_level = t.level;
    p->tail = 1.0f;                                  /* baja algo antes que la cola: las chispas, en la primera parte */
    apply(p);
    if (fresh)
        p->gain_now = p->gain;
    freq = p->res.frequency;
    bright = m_clampf(t.bright, 0.05f, 0.95f);

    /* lo que excita (Plaits Filtered noise, afinado a la nota): de sordo y grave a brillante y agudo */
    nf = freq * m_exp2f(3.0f * g);
    nq = 0.8f + 1.2f * g;
    if (nf > 0.45f) nf = 0.45f;
    plaits_noise_set(&p->noise, nf, nq, NOISE_GAIN / m_sqrtf((0.5f + nq) * 40.0f * nf));
    /* su envolvente. Golpe: la subida, de ola (80 ms) a seco (0,2 ms); la ráfaga, de 150 ms a 3 ms.
     * Aliento: la ráfaga dura más y, de la mitad para arriba, se queda rozando (nota sostenida tipo pad) */
    roce = m_clampf((a - 0.5f) / 0.4f, 0.0f, 1.0f);
    p->att_inc = 1.0f / (0.080f * m_exp2f(-8.644f * g) * sample_rate + 1.0f);
    p->dec_c = coef(0.150f * m_exp2f(-5.644f * g) * (1.0f + 4.0f * a));
    p->sustain = 0.35f * roce;
    p->rel_c = coef(0.03f + 0.4f * a);
    /* en directo, el roce dura lo que la tecla; en el patrón (un disparo), crece y se apaga solo, como una ola */
    p->hold = live ? -1 : (int32_t)((0.25f + 1.5f * roce) * sample_rate);
    p->stage = ENV_ATTACK;
    if (p->env > 1.0f) p->env = 1.0f;
    /* el chasquido del golpe seco: el pulso de Rings, solo de la mitad de Golpe hacia la derecha */
    fc = freq * semitones_to_ratio((bright * (2.0f - bright) - 0.5f) * 96.0f);
    if (fc > 0.499f) fc = 0.499f;
    rings_svf_set(&p->click, rings_tan_dirty(fc), 1.5f);
    p->pulse = 0.25f * semitones_to_ratio(fc * fc * 24.0f) / fc * m_clampf((g - 0.35f) / 0.65f, 0.0f, 1.0f);
    p->click_on = p->pulse > 0.0f;

    p->live = live;
    p->awake = p->strike = 1;
    p->age = ++clock_age;
}

/* qué voz usa una nota nueva (DISENO.md 2 y 4.7):
 *   - si esa nota aún suena (patrón o directo), se vuelve a golpear esa voz: el golpe se suma a lo que suena.
 *     Si la tecla de esa voz sigue pulsada, sigue siendo del directo (al soltarla se apaga);
 *   - una voz libre (en silencio), si la hay;
 *   - si no, se corta la nota más antigua del patrón (se apaga en FADE_MS, sin clic);
 *   - si las 3 son del directo: el directo corta su nota más antigua; el patrón no corta el directo. */
void voices_play(int note, int live)
{
    voice_t *best = 0;
    int v;
    if (note < 0 || note > 127)
        return;
    for (v = 0; v < NVOICES; v++)
        if (voice[v].awake && voice[v].note == note) {
            strike(&voice[v], note, live || held(&voice[v]));
            return;
        }
    for (v = 0; v < NVOICES; v++)
        if (!voice[v].awake) {
            strike(&voice[v], note, live);
            return;
        }
    for (v = 0; v < NVOICES; v++)                    /* la más antigua del patrón */
        if (!voice[v].live && (!best || voice[v].age < best->age))
            best = &voice[v];
    if (!best && live)
        for (v = 0; v < NVOICES; v++)                /* todas en directo: la más antigua */
            if (!best || voice[v].age < best->age)
                best = &voice[v];
    if (best) {
        cut(best);
        strike(best, note, live);
    }
}

void voices_release(int note)                        /* soltar la tecla: el roce se apaga con su cola */
{
    int v;
    for (v = 0; v < NVOICES; v++)
        if (voice[v].live && voice[v].note == note && voice[v].stage != ENV_OFF && voice[v].hold < 0)
            voice[v].stage = ENV_RELEASE;
}

void voices_silence(void)
{
    int v;
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        rings_resonator_clear(&p->res);
        p->noise.bp.s1 = p->noise.bp.s2 = p->click.s1 = p->click.s2 = 0.0f;
        ghost[v].left = 0;
        p->stage = ENV_OFF;
        p->env = p->level = 0.0f;
        p->awake = p->strike = p->click_on = 0;
        p->note = -1;
    }
}

int voices_active(void)
{
    int v, n = 0;
    for (v = 0; v < NVOICES; v++)
        n += voice[v].awake;
    return n;
}

/* lo que se suma al ruido, en x: el chasquido del golpe (Rings) */
static void click(voice_t *p, float *x, uint32_t n)
{
    uint32_t i;
    float in = p->strike ? p->pulse : 0.0f;
    for (i = 0; i < n; i++) {
        x[i] += rings_svf_lp(&p->click, in);
        in = 0.0f;
    }
    if (p->click.s1 * p->click.s1 + p->click.s2 * p->click.s2 < 1e-14f) {
        p->click.s1 = p->click.s2 = 0.0f;            /* el chasquido ya pasó */
        p->click_on = 0;
    }
}

/* una voz durante n muestras. x: lo que se suma al ruido (chasquido, chispas) y, a la salida, la
 * excitación entera; ro y re: lo que suena, parciales impares y pares (se escribe, no se suma).
 * El ruido de Plaits se calcula en el mismo bucle que los 4 primeros modos: cada muestra del ruido
 * espera a la anterior, y así el procesador hace los modos mientras tanto (el resultado es el mismo). */
static void voice_process(voice_t *p, float *x, float *ro, float *re, uint32_t n)
{
    rings_resonator_t *r = &p->res;
    uint32_t i;
    RINGS_BATCH_LOAD(r, 0);
    if (p->stage != ENV_OFF) {
        /* todo en variables locales: si no, el compilador vuelve a leer el estado de memoria en cada
         * muestra (podría ser el mismo sitio que x[]) */
        float env = p->env, sus = p->sustain, dec_c = p->dec_c, rel_c = p->rel_c, att_inc = p->att_inc;
        /* el filtro del ruido como los modos (rings.h): u = g·hp; y el ruido blanco, de -1 a 1, sale del
         * número al azar con signo de una sola vez */
        float g2 = 2.0f * p->noise.bp.g, rg = p->noise.bp.r + p->noise.bp.g, gh = p->noise.bp.g * p->noise.bp.h;
        float s1 = p->noise.bp.s1, s2 = p->noise.bp.s2, gain = p->noise.gain * (1.0f / 2147483648.0f);
        uint32_t rng = plaits_rng;
        int32_t hold = p->hold;
        int st = p->stage;
        for (i = 0; i < n; i++) {
            float w, u, bp, o = 0.0f, e = 0.0f;
            if (st == ENV_DECAY) {
                env += (sus - env) * dec_c;
                if (hold > 0 && --hold == 0)
                    st = ENV_RELEASE;                /* la ola del patrón se apaga sola */
                else if (sus <= 0.0f && env < 1e-4f)
                    st = ENV_OFF;
            } else if (st == ENV_ATTACK) {
                env += att_inc;
                if (env >= 1.0f) { env = 1.0f; st = ENV_DECAY; }
            } else if (st == ENV_RELEASE) {
                env += -env * rel_c;
                if (env < 1e-4f) st = ENV_OFF;
            } else
                env = 0.0f;
            rng = rng * 1664525u + 1013904223u;      /* = plaits_noise_next, desplegado */
            w = (float)(int32_t)rng * gain;
            u = gh * (w - rg * s1 - s2);
            bp = u + s1;
            s1 = u + bp;
            s2 += g2 * bp;
            w = bp * env + x[i];
            x[i] = w;
            RINGS_BATCH_STEP(w, o, e);
            ro[i] = o;
            re[i] = e;
        }
        plaits_rng = rng;
        p->noise.bp.s1 = s1;
        p->noise.bp.s2 = s2;
        p->hold = hold;
        p->stage = st;
        p->env = st == ENV_OFF ? 0.0f : env;
    } else
        for (i = 0; i < n; i++) {                    /* sin ruido: solo la cola (y chasquido o chispas) */
            float o = 0.0f, e = 0.0f;
            RINGS_BATCH_STEP(x[i], o, e);
            ro[i] = o;
            re[i] = e;
        }
    RINGS_BATCH_SAVE(r, 0);
    rings_resonator_process_from(r, RINGS_BATCH, x, ro, re, n);
}

/* n muestras (n <= 256): SUMA las voces en l y r (tmp: 3n de trabajo). Primero se juntan los parciales
 * impares y los pares de todas las voces; al final, el estéreo de Rings: los impares a la izquierda y los pares
 * a la derecha, con STEREO_WIDTH (cada lado lleva también un poco del otro: con 0,5, la mitad) */
void voices_render(float *l, float *r, float *tmp, uint32_t n)
{
    float q = (float)g_knob[K_INQUIETUD] * 0.01f;
    float *x = tmp, *ro = tmp + n, *re = tmp + 2 * n;
    static float odd[256], even[256];
    int v, tails = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        odd[i] = even[i] = 0.0f;
    live_left -= (float)n;
    if (live_left <= 0.0f) {                         /* notas vivas: cada LIVE_MS, hacia las ruedas de ahora */
        float k = 1.0f - m_expf(-LIVE_MS / LIVE_SMOOTH_MS);
        live_left += LIVE_MS * 0.001f * sample_rate;
        for (v = 0; v < NVOICES; v++) {
            voice_t *p = &voice[v];
            target_t t;
            if (!p->awake)
                continue;
            targets(p, &t);
            p->sm_structure += (t.structure - p->sm_structure) * k;
            p->sm_bright += (t.bright - p->sm_bright) * k;
            p->sm_damping += (t.damping - p->sm_damping) * k;
            p->sm_position += (t.position - p->sm_position) * k;
            p->sm_level += (t.level - p->sm_level) * k;
            apply(p);
        }
    }
    /* Inquietud: un único Particle noise; más chispas cuantas más notas suenan, y solo en las colas */
    for (v = 0; v < NVOICES; v++)
        tails += voice[v].awake && voice[v].stage != ENV_ATTACK && voice[v].tail > 0.05f;
    if (q > 0.0f && tails) {
        for (i = 0; i < n; i++)
            spark_buf[i] = 0.0f;
        plaits_particle_render(&sparks, q * q * 0.0015f * (float)tails, 1.0f, 3000.0f / sample_rate, 24.0f, 2.0f,
                               spark_buf, n);
    }
    for (v = 0; v < NVOICES; v++) {                  /* las voces fantasma: se apagan en línea recta, sin golpe */
        ghost_t *g = &ghost[v];
        uint32_t m = g->left < (int32_t)n ? (uint32_t)g->left : n;
        float k, dk;
        if (!m)
            continue;
        for (i = 0; i < m; i++)
            x[i] = ro[i] = re[i] = 0.0f;
        rings_resonator_process(&g->res, x, ro, re, m);
        dk = g->gain / (float)g->total;
        k = (float)g->left * dk;
        for (i = 0; i < m; i++) {
            k -= dk;
            odd[i] += ro[i] * k;
            even[i] += re[i] * k;
        }
        g->left -= (int32_t)m;
    }
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        float peak = 0.0f, dg;
        int busy;
        if (!p->awake)
            continue;                                /* en silencio: no se calcula nada */
        if (q > 0.0f && tails && p->stage != ENV_ATTACK && p->tail > 0.05f) {
            float k = SPARK_GAIN * q * p->tail;      /* las chispas, con la cola: si no suena, no hay */
            for (i = 0; i < n; i++)
                x[i] = spark_buf[i] * k;
        } else
            for (i = 0; i < n; i++)
                x[i] = 0.0f;
        if (p->click_on)
            click(p, x, n);
        p->strike = 0;
        voice_process(p, x, ro, re, n);
        dg = (p->gain - p->gain_now) / (float)n;     /* el volumen cambia muestra a muestra, sin escalones */
        for (i = 0; i < n; i++) {
            float gn = p->gain_now + dg * (float)(i + 1), so = ro[i] * gn, se = re[i] * gn, a = so + se;
            odd[i] += so;
            even[i] += se;
            if (a < 0.0f) a = -a;
            if (a > peak)
                peak = a;
        }
        p->gain_now = p->gain;
        p->level = peak;
        if (p->stage == ENV_OFF || p->stage == ENV_RELEASE)
            p->tail *= 1.0f - m_clampf(p->tail_c * (float)n, 0.0f, 1.0f);   /* la cola baja (no mientras roza) */
        busy = p->stage != ENV_OFF || p->click_on;
        if (!busy && peak < 3e-4f) {                 /* por debajo de -70 dB: la voz descansa */
            rings_resonator_clear(&p->res);
            p->awake = 0;
            p->note = -1;
            p->level = 0.0f;
        }
    }
    for (i = 0; i < n; i++) {
        l[i] += odd[i] + (1.0f - STEREO_WIDTH) * even[i];
        r[i] += even[i] + (1.0f - STEREO_WIDTH) * odd[i];
    }
}
