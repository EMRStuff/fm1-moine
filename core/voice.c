/* Moine: las voces (docs/DISENO.md 2, 4.7 y 5.1). Plaits excita; Rings es el objeto que resuena.
 *
 * Cada voz: lo que excita (el ruido filtrado de Plaits, afinado a la nota, con su envolvente: golpe o roce,
 * más el pulso de Rings para el chasquido del golpe seco) hace sonar su resonador modal de Rings. Un único
 * Particle noise de Plaits suelta chispas en las colas, que pasan por los mismos resonadores (afinadas).
 * Las cuatro ruedas de sonido se leen al golpear cada nota: el patrón guarda notas, no el sonido.
 * 3 voces para el patrón y el directo juntos (4.7). Una voz gasta solo mientras suena.
 * Estéreo (2): como Rings, los parciales impares a un lado y los pares al otro; el fundamental, en el centro (Brasa lo mueve).
 * Una voz que se corta para otra nota no se calla de golpe: lo que sonaba pasa a una voz fantasma que se
 * apaga en FADE_MS (2 y 4.7). La misma nota otra vez vuelve a golpear su voz, sin cortar la resonancia.
 * Materia (5.1, KNOB1): hasta MATERIA_CUERDA, la cuerda (el modo String de Rings), de blanda y oscura a fina y
 * brillante; después el objeto (el modo Modal): madera, metal (62,5 %) y cristal (100 %). Cada nota elige cuerda u
 * objeto al empezar, y lo mantiene hasta que se apaga: una voz nunca calcula los dos.
 * Mano (5.1, KNOB3): de apagado (corta y oscura) a libre (la duración del material) y, a la derecha, redoble:
 * la misma voz se vuelve a golpear sola, flojito, a tempo del Grid (en directo, mientras se mantiene la tecla;
 * en el Grid, hasta REDOBLE_GRID_MS, apagándose como una ola). Sin roce de ruido continuo.
 * Brasa (5.1, KNOB4): de quieto y cerrado (mono, delante) a vivo y abierto. Primero el estéreo se abre y se
 * mueve despacio (la Position de Rings, animada, y el fundamental yendo de un lado a otro); después salen las chispas, solo en las colas; y desde BRASA_SIMPATICAS, 2 cuerdas simpáticas
 * compartidas que vibran solas con lo que suena (afinadas a la nota más grave y a su quinta). Sin reverb.
 * Notas vivas (2): mientras una nota suena, su resonador se reajusta cada LIVE_MS con las ruedas de ahora,
 * acercándose a ellas poco a poco (LIVE_SMOOTH_MS), y su brillo cae despacio durante la cola.
 * Todo esto corre en el audio: el bucle principal le habla por la cola de moine.c.
 * Las partes de Rings y Plaits: Copyright 2015-2016 Emilie Gillet, licencia MIT (rings.h, plaits.h). */
#include "internal.h"
#include "rings.h"
#include "plaits.h"
#include "rings_string.h"

#define VOICE_MODES 16                               /* los de Rings con 3 voces (64 / 3 - 4, en tandas de 4) */
#define OUT_GAIN 1.6f                                /* el nivel de una voz; los acordes, al limitador */
#define NOISE_GAIN 0.6f                              /* el ruido de Plaits frente al pulso de Rings */
/* Brasa (KNOB4, 0..1): los tramos, para ajustarlos de oído */
#define BRASA_ABRE 0.40f                             /* de 0 hasta aquí: el estéreo se abre y empieza a moverse */
#define WIDTH_CERRADO 0.0f                           /* la apertura con Brasa a 0 (0: mono, delante) */
#define WIDTH_ABIERTO 0.9f                           /* y desde BRASA_ABRE (1: impares solo a la izquierda, pares solo
                                                      * a la derecha; el fundamental, solo por un lado) */
#ifndef MOVE_DEPTH
#define MOVE_DEPTH 0.10f                             /* cuánto se mueve la Position de Rings (abierto del todo) */
#endif
#ifndef PAN_MOVE
#define PAN_MOVE 0.35f                               /* cuánto va y viene el fundamental de un lado a otro (0,5: del todo) */
#endif
#define MOVE_HZ 0.17f                                /* a qué velocidad (vueltas por segundo); cada voz, desfasada */
#define BRASA_CHISPAS 0.30f                          /* desde aquí salen las chispas; crecen hasta Brasa 100 */
#define EMBER_MUL 3.0f                               /* las chispas duran esto x lo que baja el brillo (~ la nota) */
#define SPARK_DENSITY 0.0030f                        /* las chispas por muestra y por cola, a Brasa 100 */
#ifndef SPARK_GAIN
#define SPARK_GAIN 0.2f                              /* su fuerza a Brasa 100, frente al nivel de la cola */
#endif
#define BRASA_SIMPATICAS 0.60f                       /* desde aquí, las cuerdas simpáticas; crecen hasta Brasa 100 */
#ifndef SYMP_IN
#define SYMP_IN 0.02f                                /* cuánto de lo que suena las hace vibrar */
#endif
#ifndef SYMP_T60
#define SYMP_T60 2.0f                                /* lo que dura su halo en apagarse (-60 dB), en segundos */
#endif
#define SYMP_LP 0.45f                                /* el filtro suave del bucle (más bajo, más oscuras) */
#ifndef SYMP_OUT
#define SYMP_OUT 1.0f                                /* su volumen a Brasa 100 */
#endif
#define SYMP_LEN 1024                                /* a media velocidad (22 050 Hz): notas de hasta ~22 Hz */
#define LIVE_MS 20.0f                                /* cada cuánto se reajusta el resonador de una nota que suena */
#ifndef LIVE_SMOOTH_MS
#define LIVE_SMOOTH_MS 60.0f                         /* lo que tarda en llegar a un valor nuevo de rueda (sin escalones) */
#endif
#define TAIL_BRIGHT 0.6f                             /* el brillo al final de la cola, frente al del golpe */
/* Materia (KNOB1, 0..1): la cuerda, para ajustarla de oído */
#define MATERIA_CUERDA 0.25f                         /* de 0 hasta aquí, cuerda; desde aquí, objeto (madera pura) */
#define MATERIA_METAL 0.625f                         /* metal puro (y 1: cristal puro) */
/* El cristal sin chirrido: del metal (MATERIA_METAL) al cristal, una curva en S (GLASS) cierra un paso bajo
 * suave por voz (sin resonancia) y quita algo de brillo al resonador. Medido (22/12/2026): por encima de 2 kHz el
 * sonido se dispara entre Materia 70 y 75 % y llega al 95 % en cristal con golpe seco */
#define GLASS_DARK 0.10f                             /* el brillo que quita al resonador en cristal puro (0,75 -> 0,65) */
#define GLASS_LP_OPEN 16000.0f                       /* el corte con la curva a 0 (Hz): no se oye */
#ifndef GLASS_LP_HARM
#define GLASS_LP_HARM 8.0f                           /* en cristal puro, el corte: estas veces la nota... */
#endif
#ifndef GLASS_LP_MIN
#define GLASS_LP_MIN 3000.0f                         /* ...pero nunca por debajo (Hz: las notas graves)... */
#endif
#define GLASS_LP_MAX 9000.0f                         /* ...ni por encima (Hz: las agudas) */
#ifndef GLASS_LP_GOLPE
#define GLASS_LP_GOLPE 1.0f                          /* cuántas octavas lo abre el golpe seco al golpear (baja con la cola) */
#endif
#define GLASS_LP_TWO 1.5538f                         /* dos polos iguales seguidos: cada uno, más arriba (1 / 0,6436),
                                                      * para que juntos bajen 3 dB en el corte. Sin pico: nunca resuenan */
#ifndef GLASS_LEVEL
#define GLASS_LEVEL 1.41f                            /* el volumen que devuelve en cristal puro (+3 dB: el filtro quita hasta 7) */
#endif
#define STR_BRIGHT_BLANDA 0.35f                     /* el brillo de la cuerda blanda y oscura (Materia 0) */
#define STR_BRIGHT_FINA 0.70f                        /* y el de la fina y brillante (justo antes del 25 %) */
#define STR_DISP_BLANDA 0.0f                         /* la rigidez (dispersión de Rings): la blanda, nada */
#define STR_DISP_FINA 0.20f                          /* la fina, algo (los agudos un poco desafinados, como el metal) */
#define STR_DAMP_PIZZ 0.36f                          /* el Damping de Rings con la mano apagando: pizzicato (0,2-0,4 s) */
#define STR_DAMP_LIBRE 0.70f                         /* y suelta (la blanda, ~1,5 s; la fina, ~4 s) */
#define STR_DAMP_FINA 0.15f                          /* lo que dura de más la fina (su ataque brillante se apaga antes) */
#ifndef STR_EXCITE
#define STR_EXCITE 2.5f                              /* la fuerza del punteo */
#endif
#define STR_LEVEL 0.45f                              /* el volumen de la cuerda frente al de la madera */
/* Mano (KNOB3, 0..1): los tramos, para ajustarlos de oído */
#define MANO_LIBRE 0.50f                             /* de 0 hasta aquí: de apagado a libre */
#define MANO_REDOBLE_8 0.60f                         /* desde aquí: redoble en corcheas */
#define MANO_REDOBLE_16 0.75f                        /* desde aquí: en semicorcheas */
#define MANO_REDOBLE_32 0.90f                        /* desde aquí: en fusas */
#define DAMP_APAGADO 0.28f                           /* el Damping de Rings con la mano apagando (~0,1 s en Do4) */
#define DAMP_LIBRE 0.56f                             /* y suelto (unos segundos; luego, x la duración del material) */
#define APAGADO_DARK 0.12f                           /* cuánto brillo quita la mano apagando */
#define REDOBLE_LEVEL 0.4f                           /* la fuerza de cada golpe del redoble, frente al primero */
#define REDOBLE_GRID_MS 1500.0f                      /* lo que dura como mucho el redoble de una nota del Grid */
#ifndef FADE_MS
#define FADE_MS 4.0f                                 /* lo que tarda en callarse una voz cortada (sin clic) */
#endif

enum { ENV_OFF, ENV_ATTACK, ENV_DECAY };

typedef struct {
    rings_resonator_t res;                           /* el objeto (modal)... */
    rings_string_t *str;                             /* ...o la cuerda (una del montón de cuerdas, ver cut) */
    int string;                                      /* 1: esta nota es cuerda */
    float dc_x, dc_y;                                /* cuerda: lo que quita a la excitación su parte continua */
    plaits_noise_t noise;                            /* Plaits Filtered noise: lo que excita */
    rings_svf_t click;                               /* el pulso de Rings (el chasquido del golpe seco) */
    float pulse;                                     /* su fuerza al golpear (0: sin chasquido) */
    int click_on;
    /* la envolvente de la excitación (una ráfaga): sube hasta peak y baja (Golpe dice cómo) */
    int stage;
    float env, att_inc, dec_c, peak, pulse_now;
    int key;                                         /* en directo: la tecla sigue pulsada */
    float roll_wait;                                 /* redoble: muestras hasta el próximo golpe */
    float roll_t;                                    /* muestras desde que se golpeó la nota (el redoble del Grid) */
    float level;                                     /* el nivel reciente de la voz */
    float tail, tail_c;                              /* la cola esperada (1 al golpear, baja sola): el brillo */
    float ember, ember_c;                            /* lo mismo, al paso del sonido: las chispas (Brasa) */
    float gain, gain_now;                            /* el volumen de la voz (igualado por material): al que va, y
                                                      * el de ahora (se acerca muestra a muestra) */
    /* notas vivas: lo que sale de las ruedas, suavizado (sm_*) */
    float sm_structure, sm_bright, sm_damping, sm_position, sm_level, sm_glass;
    float lp[4], lp_k;                               /* el paso bajo del cristal (dos polos; impares y pares) */
    int lp_on;                                       /* 1: se calcula (la curva del cristal no es 0) */
    int note;                                       /* la nota MIDI que suena (-1: ninguna) */
    int live;                                        /* 1: la tocas en directo; 0: es del patrón */
    int awake, strike;                               /* suena / golpear en este bloque */
    uint32_t age;                                    /* cuándo se golpeó (más alto = más nuevo) */
} voice_t;

static voice_t voice[NVOICES];
typedef struct {                                     /* lo que sonaba en una voz cortada, mientras se apaga */
    rings_resonator_t res;
    rings_string_t *str;                             /* si era cuerda: la suya (pasa de la voz a la fantasma) */
    int string;
    float gain;                                      /* el volumen de la voz */
    float lp[4], lp_k;                               /* su paso bajo del cristal, tal como estaba */
    int lp_on;
    int32_t left, total;                            /* muestras que le quedan (0: libre), de cuántas */
} ghost_t;
static ghost_t ghost[NVOICES];
/* las cuerdas: una por voz y una de repuesto. Al cortar una voz de cuerda, su cuerda pasa a la fantasma (sin
 * copiarla) y la voz se queda con la de repuesto (vacía) */
static rings_string_t strings[NVOICES + 1];
static plaits_particle_t sparks;
static float sample_rate = 44100.0f;
static uint32_t clock_age;
static float live_left;                              /* muestras hasta el próximo reajuste de las notas vivas */
static float spark_buf[256];
static float move_phase;                             /* Brasa: el movimiento lento del estéreo (0..1) */
static float width_now;                              /* la apertura del estéreo de ahora (se acerca bloque a bloque) */
/* las cuerdas simpáticas (Brasa): un eco corto con realimentación y un filtro suave, a media velocidad */
typedef struct {
    float line[SYMP_LEN];
    float delay, delay_to;                           /* el eco (en muestras a media velocidad), y al que va */
    float fb;                                        /* la realimentación: dura SYMP_T60, sea cual sea la nota */
    float lp, prev;                                  /* el filtro del bucle; la muestra anterior (de vuelta a 44,1) */
    int32_t w;
} symp_t;
static symp_t symp[2];
static int symp_note;                                /* la nota a la que están afinadas (-1: ninguna) */
static int symp_on;                                  /* 1: suenan (o les queda algo); 0: calladas, sin gastar */
static float symp_gain;                              /* su volumen de ahora (se acerca bloque a bloque) */

/* Brasa, 0..1, en sus dos primeros tramos: cuánto abierto (y movido) y cuántas chispas */
static float brasa(void) { return (float)g_knob[K_BRASA] * 0.01f; }
static float brasa_open(void) { return m_clampf(brasa() / BRASA_ABRE, 0.0f, 1.0f); }
static float brasa_sparks(void) { return m_clampf((brasa() - BRASA_CHISPAS) / (1.0f - BRASA_CHISPAS), 0.0f, 1.0f); }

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

static void symp_clear(void)
{
    int k, i;
    for (k = 0; k < 2; k++) {
        for (i = 0; i < SYMP_LEN; i++)
            symp[k].line[i] = 0.0f;
        symp[k].lp = symp[k].prev = 0.0f;
        symp[k].w = 0;
        symp[k].delay = symp[k].delay_to = 100.0f;
        symp[k].fb = 0.0f;
    }
    symp_note = -1;
    symp_on = 0;
    symp_gain = 0.0f;
}

/* afinarlas a una nota (la más grave) y a su quinta. El filtro del bucle retrasa (1 - k) / k muestras: se
 * descuenta, para que suenen afinadas */
static void symp_tune(int note, int jump)
{
    int k;
    float hz = 440.0f * semitones_to_ratio((float)note - 69.0f);
    for (k = 0; k < 2; k++) {
        float d = 0.5f * sample_rate / (k ? hz * 1.4983071f : hz) - (1.0f - SYMP_LP) / SYMP_LP;
        while (d > (float)(SYMP_LEN - 4))
            d *= 0.5f;                               /* más grave de lo que cabe: una octava arriba */
        if (d < 2.0f)
            d = 2.0f;
        symp[k].delay_to = d;
        symp[k].fb = m_exp2f(-9.965784f * (d + (1.0f - SYMP_LP) / SYMP_LP) / (0.5f * sample_rate * SYMP_T60));
        if (jump)
            symp[k].delay = d;
    }
    symp_note = note;
}

/* n muestras (par): las cuerdas simpáticas oyen lo que suena (in) y SUMAN su halo en l y r, una a cada lado
 * con la apertura de Brasa */
static float symp_process(const float *in, float *l, float *r, uint32_t n, float g0, float g1, float w)
{
    float dg = (g1 - g0) / (float)n, g = g0, cross = 1.0f - w, pk = 0.0f;
    uint32_t i;
    int k;
    /* el eco, dentro del bloque, en línea recta hacia donde va (al reafinar, se desliza en unos 10 ms); el
     * punto de lectura, como un número fijo más un trozo que avanza */
    float dd[2], dl[2];
    for (k = 0; k < 2; k++) {
        float to = symp[k].delay + 0.25f * (symp[k].delay_to - symp[k].delay);
        dd[k] = (to - symp[k].delay) / (float)(n / 2);
        dl[k] = symp[k].delay;
        symp[k].delay = to;
    }
    for (i = 0; i < n; i += 2) {
        float x = SYMP_IN * (in[i] + in[i + 1]), y[2];
        for (k = 0; k < 2; k++) {
            symp_t *c = &symp[k];
            float rp, f, d;
            int32_t i0, i1;
            dl[k] += dd[k];
            rp = (float)c->w - dl[k];
            if (rp < 0.0f) rp += (float)SYMP_LEN;
            i0 = (int32_t)rp;
            f = rp - (float)i0;
            i1 = i0 + 1 < SYMP_LEN ? i0 + 1 : 0;
            d = c->line[i0] + f * (c->line[i1] - c->line[i0]);
            c->lp += SYMP_LP * (d - c->lp);
            y[k] = x + c->fb * c->lp;
            c->line[c->w] = y[k];
            if (++c->w >= SYMP_LEN) c->w = 0;
        }
        {                                            /* de vuelta a 44,1 kHz: la de en medio, interpolada */
            float a0 = 0.5f * (symp[0].prev + y[0]), b0 = 0.5f * (symp[1].prev + y[1]);
            l[i] += g * (a0 + cross * b0);
            r[i] += g * (b0 + cross * a0);
            g += dg;
            l[i + 1] += g * (y[0] + cross * y[1]);
            r[i + 1] += g * (y[1] + cross * y[0]);
            g += dg;
            symp[0].prev = y[0];
            symp[1].prev = y[1];
            for (k = 0; k < 2; k++)
                if (y[k] > pk) pk = y[k];
                else if (-y[k] > pk) pk = -y[k];
        }
    }
    return pk;                                       /* lo más fuerte del bloque (sin el volumen) */
}

void voices_init(uint32_t sr)
{
    int v;
    sample_rate = (float)sr;
    clock_age = 0;
    live_left = 0.0f;
    move_phase = 0.0f;
    width_now = lerp(WIDTH_CERRADO, WIDTH_ABIERTO, brasa_open());
    plaits_particle_init(&sparks);
    symp_clear();
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        rings_resonator_init(&p->res);
        rings_resonator_set_resolution(&p->res, VOICE_MODES);
        p->str = &strings[v];
        rings_string_init(p->str, 1, sample_rate);
        p->string = 0;
        rings_svf_init(&p->noise.bp);
        p->noise.gain = 0.0f;
        rings_svf_init(&p->click);
        p->lp[0] = p->lp[1] = p->lp[2] = p->lp[3] = 0.0f;
        p->lp_k = 1.0f;
        p->lp_on = 0;
        p->sm_glass = 0.0f;
        p->stage = ENV_OFF;
        p->env = p->level = 0.0f;
        p->note = -1;
        p->live = p->awake = p->strike = p->click_on = 0;
        p->age = 0;
        ghost[v].left = 0;
        ghost[v].string = 0;
        ghost[v].lp_on = 0;
    }
    rings_string_init(&strings[NVOICES], 1, sample_rate);
}

/* una cuerda que no usa nadie (ni una voz ni una fantasma que aún suena); si no la hay, se le quita a la
 * fantasma que menos le queda (caso raro: tres cortes de cuerda en FADE_MS) */
static rings_string_t *free_string(void)
{
    int k, v, used;
    ghost_t *least = 0;
    for (k = 0; k <= NVOICES; k++) {
        rings_string_t *c = &strings[k];
        used = 0;
        for (v = 0; v < NVOICES; v++)
            used |= voice[v].str == c || (ghost[v].left > 0 && ghost[v].string && ghost[v].str == c);
        if (!used)
            return c;
    }
    for (v = 0; v < NVOICES; v++)
        if (ghost[v].left > 0 && ghost[v].string && (!least || ghost[v].left < least->left))
            least = &ghost[v];
    least->left = 0;
    least->string = 0;
    return least->str;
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
    g->left = 0;                                     /* (la que tenía, si sonaba, se acaba aquí) */
    g->string = p->string;
    if (p->string) {
        g->str = p->str;                             /* la cuerda que suena se va con la fantasma */
        p->str = free_string();
        rings_string_clear(p->str);
    } else {
        rings_resonator_copy(&g->res, &p->res);
        rings_resonator_clear(&p->res);
    }
    for (k = 0; k < 4; k++) {                        /* la fantasma sigue con el filtro que llevaba */
        g->lp[k] = p->lp[k];
        p->lp[k] = 0.0f;
    }
    g->lp_k = p->lp_k;
    g->lp_on = p->lp_on && !p->string;
    g->gain = p->gain;
    g->total = g->left = (int32_t)(FADE_MS * 0.001f * sample_rate);
    p->awake = 0;                                    /* la voz, vacía: la nota que viene empieza de cero */
    p->click.s1 = p->click.s2 = 0.0f;
    p->env = 0.0f;
}

/* ¿la tecla de esta voz sigue pulsada? (en directo, antes de soltarla) */
static int held(const voice_t *p) { return p->live && p->key; }

/* las cuatro ruedas (DISENO.md 5.1), ahora, convertidas en el sonido de una nota: lo que el resonador busca */
typedef struct { float structure, bright, damping, position, level, dur_mul, glass; } target_t;

static void targets(const voice_t *p, target_t *t)
{
    float m = (float)g_knob[K_MATERIA] * 0.01f, g = (float)g_knob[K_GOLPE] * 0.01f;
    float h = (float)g_knob[K_MANO] * 0.01f, x = m_clampf(h / MANO_LIBRE, 0.0f, 1.0f);
    if (p->string) {
        /* la cuerda: de blanda y oscura a fina y brillante (la rigidez, en structure). Si Materia ya está en el
         * objeto, la nota sigue siendo cuerda: la más fina */
        float c = m_clampf(m / MATERIA_CUERDA, 0.0f, 1.0f);
        t->structure = lerp(STR_DISP_BLANDA, STR_DISP_FINA, c);
        t->bright = lerp(STR_BRIGHT_BLANDA, STR_BRIGHT_FINA, c);
        t->level = STR_LEVEL;
        t->dur_mul = 1.0f;
        /* Golpe: el punto donde se puntea (del centro, redondo, al puente, fino) y la dureza (yema -> púa) */
        t->position = lerp(0.5f, 0.12f, g);
        t->bright += (g - 0.5f) * 0.16f;
        /* Mano: pizzicato -> libre (y el trémolo, libre) */
        t->damping = lerp(STR_DAMP_PIZZ, STR_DAMP_LIBRE, m_sqrtf(x)) + STR_DAMP_FINA * c;
        t->bright -= APAGADO_DARK * (1.0f - x);
        t->glass = 0.0f;                             /* la cuerda no lleva el filtro del cristal */
        return;
    }
    /* el objeto: madera (25 %) -> metal (62,5 %) -> cristal (100 %); si Materia ya está en la cuerda, la nota
     * sigue siendo objeto: madera pura */
    m = m_clampf((m - MATERIA_CUERDA) / (1.0f - MATERIA_CUERDA), 0.0f, 1.0f);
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
    {                                                /* el cristal: la curva en S, de 0 en el metal a 1 en el cristal */
        float a = m_clampf(2.0f * m - 1.0f, 0.0f, 1.0f);
        t->glass = a * a * (3.0f - 2.0f * a);
        t->bright -= GLASS_DARK * t->glass;
        t->level *= 1.0f + (GLASS_LEVEL - 1.0f) * t->glass;
    }
    /* Golpe: Position del centro (redondo) al borde (fino); Brightness baja con la entrada suave, sube con el seco */
    t->position = lerp(0.5f, 0.12f, g);
    t->bright += (g - 0.5f) * 0.16f;
    /* Mano: de apagado (Damping corto, más oscuro) a libre; el redoble, libre. Por la duración del material
     * (4 décadas en 0..1 de Damping) */
    t->damping = lerp(DAMP_APAGADO, DAMP_LIBRE, m_sqrtf(x)) + m_log2f(t->dur_mul) * (0.30103f / 4.0f);
    t->bright -= APAGADO_DARK * (1.0f - x);
}

/* el resonador de la voz con lo suavizado; el brillo cae durante la cola (tail: de 1 al golpear hacia 0) */
static void apply(voice_t *p)
{
    float bright = m_clampf(p->sm_bright * (TAIL_BRIGHT + (1.0f - TAIL_BRIGHT) * p->tail), 0.05f, 0.95f);
    int32_t i;
    float mv = brasa_open() * m_sinf(2.0f * M_PI_F * (move_phase + (float)(p - voice) * (1.0f / 3.0f)));
    p->res.frequency = 440.0f * semitones_to_ratio((float)p->note - 69.0f) / sample_rate;
    p->gain = OUT_GAIN * p->sm_level;
    if (p->string) {                                 /* la cuerda: Rings la va ajustando en cada bloque */
        rings_string_t *c = p->str;
        float lf = m_clampf(p->sm_damping, 0.0f, 0.95f), f = p->res.frequency;
        while (f * (float)(RINGS_STRING_DELAY - 8) < 1.0f)
            f *= 2.0f;                               /* más grave de lo que cabe en la cuerda: una octava arriba */
        c->frequency = f;
        c->dispersion = p->sm_structure;
        c->brightness = bright;
        c->damping = lf;
        c->position = m_clampf(p->sm_position + MOVE_DEPTH * mv, 0.02f, 0.98f);   /* Brasa: el punto se mueve */
        lf *= 2.0f - lf;                             /* lo que dura (el RT60 de Rings): la cola, al mismo paso */
        p->tail_c = coef(0.07f * semitones_to_ratio(lf * 96.0f) * 0.05f);
        p->ember_c = p->tail_c * (1.0f / EMBER_MUL);
        return;
    }
    p->res.structure = m_clampf(p->sm_structure, 0.0f, 0.99f);
    p->res.brightness = bright * bright;             /* (Rings le pasa el brillo al cuadrado) */
    p->res.damping = m_clampf(p->sm_damping, 0.0f, 0.995f);
    /* Brasa: la Position se mueve despacio alrededor de la del Golpe (cada voz, a un tercio de vuelta de la otra):
     * cambia qué parciales suenan, y con ellos el reparto entre izquierda (impares) y derecha (pares) */
    p->res.position = m_clampf(p->sm_position + MOVE_DEPTH * mv, 0.02f, 0.98f);
    p->res.pan = 0.5f + PAN_MOVE * mv;               /* y el fundamental (que la Position no mueve) va y viene */
    rings_resonator_update(&p->res);
    p->lp_on = p->sm_glass > 0.002f;
    if (p->lp_on) {                                  /* el paso bajo del cristal: el corte, con la nota */
        float f0 = p->res.frequency * sample_rate, g = (float)g_knob[K_GOLPE] * 0.01f;
        float shut = m_clampf(GLASS_LP_HARM * f0, GLASS_LP_MIN, GLASS_LP_MAX) * m_exp2f(GLASS_LP_GOLPE * g * p->tail);
        float fc = GLASS_LP_OPEN * m_exp2f(p->sm_glass * m_log2f(shut * (1.0f / GLASS_LP_OPEN)));
        p->lp_k = 1.0f - m_expf(-2.0f * M_PI_F * GLASS_LP_TWO * m_clampf(fc, 20.0f, GLASS_LP_OPEN) / sample_rate);
    }
    for (i = p->res.num_modes; i < p->res.resolution; i++)
        p->res.s1[i] = p->res.s2[i] = 0.0f;          /* modos que dejan de calcularse: sin restos si vuelven */
    p->tail_c = coef(0.05f * m_exp2f(8.0f * p->res.damping));   /* lo que tarda la cola, con la duración de ahora */
    p->ember_c = p->tail_c * (1.0f / EMBER_MUL);
}

/* golpear la voz con una nota: las cuatro ruedas, ahora, dan el sonido de partida de la nota */
static void strike(voice_t *p, int note, int live)
{
    int fresh = !p->awake || p->note != note;        /* desde el silencio o cortada: sin nada que suavizar */
    float g = (float)g_knob[K_GOLPE] * 0.01f;
    float freq, fc, nf, nq, bright;
    target_t t;
    if (fresh)                                       /* cuerda u objeto: lo elige la nota al empezar */
        p->string = g_knob[K_MATERIA] * 0.01f < MATERIA_CUERDA;
    p->note = note;
    targets(p, &t);
    p->sm_structure = t.structure;                   /* el golpe toma las ruedas tal como están */
    p->sm_bright = t.bright;
    p->sm_damping = t.damping;
    p->sm_position = t.position;
    p->sm_level = t.level;
    p->sm_glass = t.glass;
    p->tail = 1.0f;                                  /* baja algo antes que la cola: el brillo cae pronto */
    p->ember = 1.0f;
    apply(p);
    if (fresh) {
        p->gain_now = p->gain;
        p->str->snap = p->string;                    /* la cuerda empieza ya afinada a la nota */
        p->dc_x = p->dc_y = 0.0f;
    }
    freq = p->res.frequency;
    bright = m_clampf(t.bright, 0.05f, 0.95f);

    /* lo que excita (Plaits Filtered noise, afinado a la nota): de sordo y grave a brillante y agudo */
    nf = freq * m_exp2f((p->string ? 4.0f : 3.0f) * g);
    nq = 0.8f + 1.2f * g;
    if (nf > 0.45f) nf = 0.45f;
    plaits_noise_set(&p->noise, nf, nq, NOISE_GAIN / m_sqrtf((0.5f + nq) * 40.0f * nf));
    if (p->string) {
        /* en la cuerda, un punteo: la ráfaga, siempre corta (una larga la frotaría). Golpe: de yema (sube en
         * 6 ms, baja en 12 ms, sorda) a púa (0,2 ms y 2 ms, brillante) */
        float len = 0.006f * m_exp2f(-4.907f * g) + 0.012f * m_exp2f(-2.585f * g);
        p->att_inc = 1.0f / (0.006f * m_exp2f(-4.907f * g) * sample_rate + 1.0f);
        p->dec_c = coef(0.012f * m_exp2f(-2.585f * g));
        p->noise.gain *= STR_EXCITE * m_sqrtf(0.018f / len);   /* la misma energía, corta o larga */
    } else {
        /* su envolvente, una ráfaga. Golpe: la subida, de ola (80 ms) a seco (0,2 ms); la bajada, de 150 ms a 3 ms */
        p->att_inc = 1.0f / (0.080f * m_exp2f(-8.644f * g) * sample_rate + 1.0f);
        p->dec_c = coef(0.150f * m_exp2f(-5.644f * g));
    }
    p->peak = 1.0f;
    p->stage = ENV_ATTACK;
    if (p->env > 1.0f) p->env = 1.0f;
    /* el chasquido del golpe seco: el pulso de Rings, solo de la mitad de Golpe hacia la derecha */
    fc = freq * semitones_to_ratio((bright * (2.0f - bright) - 0.5f) * 96.0f);
    if (fc > 0.499f) fc = 0.499f;
    rings_svf_set(&p->click, rings_tan_dirty(fc), 1.5f);
    p->pulse = 0.25f * semitones_to_ratio(fc * fc * 24.0f) / fc * m_clampf((g - 0.35f) / 0.65f, 0.0f, 1.0f);
    if (p->string)
        p->pulse = 0.0f;                             /* en la cuerda no: su pulso la deja con un golpe sordo (casi
                                                      * continua), y la dureza ya la da la ráfaga de ruido */
    p->pulse_now = p->pulse;
    p->click_on = p->pulse > 0.0f;

    p->live = live;
    p->key = live;                                   /* (en directo, la tecla está pulsada) */
    p->roll_t = 0.0f;
    p->roll_wait = -1.0f;                            /* el redoble empieza a contar cuando toque */
    p->awake = p->strike = 1;
    p->age = ++clock_age;
}

/* qué voz usa una nota nueva (DISENO.md 2 y 4.7, v1.5: manda el patrón). Devuelve 1 si la nota suena:
 *   - si esa nota aún suena (patrón o directo), se vuelve a golpear esa voz: el golpe se suma a lo que suena.
 *     Si la tecla de esa voz sigue pulsada, sigue siendo del directo (al soltarla se acaba el redoble);
 *   - una voz libre (en silencio), si la hay;
 *   - si no, en directo: no suena (nunca se corta una nota del patrón por tocar en directo);
 *   - si no, del patrón: se corta su nota más antigua del patrón (y si las 3 son del directo, la más antigua
 *     del directo). Se apaga en FADE_MS, sin clic. */
int voices_play(int note, int live)
{
    voice_t *best = 0;
    int v;
    if (note < 0 || note > 127)
        return 0;
    for (v = 0; v < NVOICES; v++)
        if (voice[v].awake && voice[v].note == note) {
            int keep = live || held(&voice[v]);
            if (voice[v].string != (g_knob[K_MATERIA] * 0.01f < MATERIA_CUERDA))
                cut(&voice[v]);                      /* ha cruzado el 25 %: la nota vieja se apaga, la nueva es otra */
            strike(&voice[v], note, keep);
            return 1;
        }
    for (v = 0; v < NVOICES; v++)
        if (!voice[v].awake) {
            strike(&voice[v], note, live);
            return 1;
        }
    /* sin voz libre: se corta la que empezó a sonar antes, sea del patrón o en directo, y la nueva siempre suena
     * (Alberto, 22/12/2026: tocar en JAM encima del patrón abre paso, más de directo). El corte, sin clic */
    for (v = 0; v < NVOICES; v++)
        if (!best || voice[v].age < best->age)
            best = &voice[v];
    cut(best);
    strike(best, note, live);
    return 1;
}

void voices_release(int note)                        /* soltar la tecla: se acaba el redoble; la cola sigue */
{
    int v;
    for (v = 0; v < NVOICES; v++)
        if (voice[v].live && voice[v].note == note)
            voice[v].key = 0;
}

void voices_silence(void)
{
    int v;
    for (v = 0; v < NVOICES; v++) {
        voice_t *p = &voice[v];
        rings_resonator_clear(&p->res);
        if (p->string)
            rings_string_clear(p->str);
        p->noise.bp.s1 = p->noise.bp.s2 = p->click.s1 = p->click.s2 = 0.0f;
        p->lp[0] = p->lp[1] = p->lp[2] = p->lp[3] = 0.0f;
        ghost[v].left = 0;
        p->stage = ENV_OFF;
        p->env = p->level = 0.0f;
        p->awake = p->strike = p->click_on = 0;
        p->note = -1;
    }
}

int voices_sympathetic(void) { return symp_on; }

int voices_sounding(int note)                         /* 1: alguna voz suena con esa nota */
{
    int v;
    for (v = 0; v < NVOICES; v++)
        if (voice[v].awake && voice[v].note == note)
            return 1;
    return 0;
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
    float in = p->strike ? p->pulse_now : 0.0f;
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
/* la cuerda: primero la excitación (el mismo ruido con su envolvente, sumado a x), luego la cuerda de Rings.
 * Como en Rings, la cuerda sale por un lado (ro) y lo que se oye en el punto de punteo por el otro (re) */
static void string_process(voice_t *p, float *x, float *ro, float *re, uint32_t n)
{
    uint32_t i;
    if (p->stage != ENV_OFF) {
        float env = p->env, pk = p->peak, dec_c = p->dec_c, att = p->att_inc * p->peak;
        float g2 = 2.0f * p->noise.bp.g, rg = p->noise.bp.r + p->noise.bp.g, gh = p->noise.bp.g * p->noise.bp.h;
        float s1 = p->noise.bp.s1, s2 = p->noise.bp.s2, gain = p->noise.gain * (1.0f / 2147483648.0f);
        uint32_t rng = plaits_rng;
        int st = p->stage;
        for (i = 0; i < n; i++) {
            float w, u, bp;
            if (st == ENV_DECAY) {
                env -= env * dec_c;
                if (env < 1e-4f)
                    st = ENV_OFF;
            } else if (st == ENV_ATTACK) {
                env += att;
                if (env >= pk) { env = pk; st = ENV_DECAY; }
            } else
                env = 0.0f;
            rng = rng * 1664525u + 1013904223u;
            w = (float)(int32_t)rng * gain;
            u = gh * (w - rg * s1 - s2);
            bp = u + s1;
            s1 = u + bp;
            s2 += g2 * bp;
            x[i] += bp * env;
        }
        plaits_rng = rng;
        p->noise.bp.s1 = s1;
        p->noise.bp.s2 = s2;
        p->stage = st;
        p->env = st == ENV_OFF ? 0.0f : env;
    }
    {                                                /* sin parte continua (una ráfaga corta la tiene): en la
                                                      * cuerda se quedaría dando vueltas, sin sonar */
        float dx = p->dc_x, dy = p->dc_y, pole = 1.0f - 2.0f * M_PI_F * 20.0f / sample_rate;
        for (i = 0; i < n; i++) {
            dy = dy * pole + x[i] - dx;
            dx = x[i];
            x[i] = dy;
            ro[i] = re[i] = 0.0f;
        }
        p->dc_x = dx;
        p->dc_y = dy;
    }
    rings_string_process(p->str, x, ro, re, n);
}

static void voice_process(voice_t *p, float *x, float *ro, float *re, uint32_t n)
{
    rings_resonator_t *r = &p->res;
    uint32_t i;
    if (p->string) {
        string_process(p, x, ro, re, n);
        return;
    }
    {
    RINGS_BATCH0_LOAD(r);
    if (p->stage != ENV_OFF) {
        /* todo en variables locales: si no, el compilador vuelve a leer el estado de memoria en cada
         * muestra (podría ser el mismo sitio que x[]) */
        float env = p->env, pk = p->peak, dec_c = p->dec_c, att = p->att_inc * p->peak;
        /* el filtro del ruido como los modos (rings.h): u = g·hp; y el ruido blanco, de -1 a 1, sale del
         * número al azar con signo de una sola vez */
        float g2 = 2.0f * p->noise.bp.g, rg = p->noise.bp.r + p->noise.bp.g, gh = p->noise.bp.g * p->noise.bp.h;
        float s1 = p->noise.bp.s1, s2 = p->noise.bp.s2, gain = p->noise.gain * (1.0f / 2147483648.0f);
        uint32_t rng = plaits_rng;
        int st = p->stage;
        for (i = 0; i < n; i++) {
            float w, u, bp, o = 0.0f, e = 0.0f;
            if (st == ENV_DECAY) {
                env -= env * dec_c;
                if (env < 1e-4f)
                    st = ENV_OFF;
            } else if (st == ENV_ATTACK) {
                env += att;
                if (env >= pk) { env = pk; st = ENV_DECAY; }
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
            RINGS_BATCH0_STEP(w, o, e);
            ro[i] = o;
            re[i] = e;
        }
        plaits_rng = rng;
        p->noise.bp.s1 = s1;
        p->noise.bp.s2 = s2;
        p->stage = st;
        p->env = st == ENV_OFF ? 0.0f : env;
    } else
        for (i = 0; i < n; i++) {                    /* sin ruido: solo la cola (y chasquido o chispas) */
            float o = 0.0f, e = 0.0f;
            RINGS_BATCH0_STEP(x[i], o, e);
            ro[i] = o;
            re[i] = e;
        }
    RINGS_BATCH_SAVE(r, 0);
    rings_resonator_process_from(r, RINGS_BATCH, x, ro, re, n);
    }
}

/* el redoble (Mano a la derecha): cada cuántas muestras, a tempo del Grid; 0 si Mano no está en el redoble */
static float roll_every(void)
{
    float h = (float)g_knob[K_MANO] * 0.01f, beat = 60.0f / (float)g_bpm * sample_rate;   /* una negra */
    if (h >= MANO_REDOBLE_32) return beat * 0.125f;  /* fusas */
    if (h >= MANO_REDOBLE_16) return beat * 0.25f;   /* semicorcheas */
    if (h >= MANO_REDOBLE_8) return beat * 0.5f;     /* corcheas */
    return 0.0f;
}

/* ¿sigue el redoble de esta voz, y con qué fuerza el próximo golpe? En directo, mientras la tecla está pulsada;
 * en el Grid, hasta REDOBLE_GRID_MS, cada golpe más flojo (se apaga como una ola) */
static int roll_amp(const voice_t *p, float every, float pos, float *amp)   /* pos: muestras ya hechas del bloque */
{
    float t, len = REDOBLE_GRID_MS * 0.001f * sample_rate;
    if (every <= 0.0f)
        return 0;
    if (p->live) {
        *amp = REDOBLE_LEVEL;
        return p->key;
    }
    t = (p->roll_t + pos + (p->roll_wait > 0.0f ? p->roll_wait : 0.0f)) / len;   /* cuándo toca el próximo golpe */
    if (t >= 1.0f)
        return 0;
    *amp = REDOBLE_LEVEL * 0.5f * (1.0f + m_cosf(M_PI_F * t));
    return 1;
}

/* un golpe del redoble: la misma voz, la misma nota y el mismo sonido, más flojo; su resonancia sigue */
static void roll_hit(voice_t *p, float amp)
{
    p->peak = amp;
    p->stage = p->env < amp ? ENV_ATTACK : ENV_DECAY;
    p->pulse_now = p->pulse * amp;
    p->click_on = p->pulse_now > 0.0f;
    p->strike = 1;
    if (p->tail < amp)
        p->tail = amp;                               /* vuelve a brillar un poco */
    if (p->ember < amp)
        p->ember = amp;
}

/* el paso bajo del cristal sobre un bloque: dos polos seguidos (12 dB por octava, sin pico), impares (o) y pares
 * (e) en el mismo bucle (dos cálculos que no se esperan). Apagado (on = 0), solo sigue al sonido: al encenderse
 * arranca desde la última muestra, sin clic */
static void lp_block(float *st, float k, float *o, float *e, uint32_t n, int on)
{
    float a = st[0], b = st[1], c = st[2], d = st[3];
    uint32_t i;
    if (!on) {
        if (n) {
            st[0] = st[1] = o[n - 1];
            st[2] = st[3] = e[n - 1];
        }
        return;
    }
    for (i = 0; i < n; i++) {
        a += k * (o[i] - a);
        c += k * (e[i] - c);
        b += k * (a - b);
        d += k * (c - d);
        o[i] = b;
        e[i] = d;
    }
    st[0] = a; st[1] = b; st[2] = c; st[3] = d;
}

/* n muestras (n <= 256): SUMA las voces en l y r (tmp: 3n de trabajo). Primero se juntan los parciales
 * impares y los pares de todas las voces; al final, el estéreo de Rings: los impares a la izquierda y los pares
 * a la derecha, con la apertura de Brasa (cada lado lleva también un poco del otro: con 0,5, la mitad) */
void voices_render(float *l, float *r, float *tmp, uint32_t n)
{
    float q = brasa_sparks(), wn = lerp(WIDTH_CERRADO, WIDTH_ABIERTO, brasa_open()), w, dw;
    float *x = tmp, *ro = tmp + n, *re = tmp + 2 * n;
    static float odd[256], even[256];
    int v, tails = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        odd[i] = even[i] = 0.0f;
    move_phase += MOVE_HZ * (float)n / sample_rate;
    if (move_phase >= 1.0f)
        move_phase -= 1.0f;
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
            p->sm_glass += (t.glass - p->sm_glass) * k;
            apply(p);
        }
    }
    /* Brasa: un único Particle noise; más chispas cuantas más notas suenan, y solo en las colas */
    for (v = 0; v < NVOICES; v++)
        tails += voice[v].awake && voice[v].stage != ENV_ATTACK && voice[v].ember > 0.05f;
    if (q > 0.0f && tails) {
        float d = q * q * SPARK_DENSITY * (float)tails;
        for (i = 0; i < n; i++)
            spark_buf[i] = 0.0f;
        /* (como Plaits: cada chispa, de fuerza 0..1; el número al azar que la suelta es menor que d) */
        plaits_particle_render(&sparks, d, 1.0f / d, 3000.0f / sample_rate, 24.0f, 2.0f, spark_buf, n);
    }
    for (v = 0; v < NVOICES; v++) {                  /* las voces fantasma: se apagan en línea recta, sin golpe */
        ghost_t *g = &ghost[v];
        uint32_t m = g->left < (int32_t)n ? (uint32_t)g->left : n;
        float k, dk;
        if (!m)
            continue;
        for (i = 0; i < m; i++)
            x[i] = ro[i] = re[i] = 0.0f;
        if (g->string)
            rings_string_process(g->str, x, ro, re, m);
        else
            rings_resonator_process(&g->res, x, ro, re, m);
        if (g->lp_on)
            lp_block(g->lp, g->lp_k, ro, re, m, 1);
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
        if (q > 0.0f && tails && p->stage != ENV_ATTACK && p->ember > 0.05f) {
            float k = SPARK_GAIN * q * p->ember;     /* las chispas, con la cola: si no suena, no hay */
            for (i = 0; i < n; i++)
                x[i] = spark_buf[i] * k;
        } else
            for (i = 0; i < n; i++)
                x[i] = 0.0f;
        {                                            /* el bloque, partido en cada golpe del redoble */
            uint32_t pos = 0;
            float every = roll_every(), amp;
            int rolling = roll_amp(p, every, 0.0f, &amp);
            if (!rolling)
                p->roll_wait = every;                /* cuando empiece, el primer golpe a un intervalo */
            else if (p->roll_wait < 0.0f)
                p->roll_wait = every;
            while (pos < n) {
                uint32_t seg = n - pos;
                int hit = 0;
                if (rolling && p->roll_wait < (float)seg) {
                    seg = p->roll_wait > 0.0f ? (uint32_t)p->roll_wait : 0u;
                    hit = 1;
                }
                if (seg) {
                    if (p->click_on)
                        click(p, x + pos, seg);
                    p->strike = 0;
                    voice_process(p, x + pos, ro + pos, re + pos, seg);
                    p->roll_wait -= (float)seg;
                    pos += seg;
                }
                if (hit) {
                    roll_hit(p, amp);
                    p->roll_wait += every;
                    rolling = roll_amp(p, every, (float)pos, &amp);
                }
            }
            p->roll_t += (float)n;
        }
        lp_block(p->lp, p->lp_k, ro, re, n, p->lp_on && !p->string);   /* el cristal, más suave */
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
        if (p->stage == ENV_OFF) {                   /* la cola baja (no mientras excita) */
            p->tail *= 1.0f - m_clampf(p->tail_c * (float)n, 0.0f, 1.0f);
            p->ember *= 1.0f - m_clampf(p->ember_c * (float)n, 0.0f, 1.0f);
        }
        busy = p->stage != ENV_OFF || p->click_on || (held(p) && roll_every() > 0.0f);
        if (!busy && peak < 3e-4f) {                 /* por debajo de -70 dB: la voz descansa */
            rings_resonator_clear(&p->res);
            if (p->string)
                rings_string_clear(p->str);
            p->awake = 0;
            p->note = -1;
            p->level = 0.0f;
        }
    }
    {                                                /* las cuerdas simpáticas: desde BRASA_SIMPATICAS */
        float sg = m_clampf((brasa() - BRASA_SIMPATICAS) / (1.0f - BRASA_SIMPATICAS), 0.0f, 1.0f) * SYMP_OUT;
        int lowest = 128;
        for (v = 0; v < NVOICES; v++)
            if (voice[v].awake && voice[v].note >= 0 && voice[v].note < lowest)
                lowest = voice[v].note;
        if (sg > 0.0f && lowest < 128) {
            if (!symp_on)
                symp_tune(lowest, 1);                /* desde el silencio: ya afinadas */
            else if (lowest != symp_note)
                symp_tune(lowest, 0);                /* han cambiado las notas: se reafinan */
            symp_on = 1;
        }
        if (symp_on) {
            float pk = 0.0f;
            for (i = 0; i < n; i++)
                x[i] = odd[i] + even[i];
            if (lowest == 128 || sg == 0.0f)
                for (i = 0; i < n; i++)
                    x[i] = 0.0f;                     /* nada que las haga vibrar: les queda su halo */
            pk = symp_process(x, l, r, n & ~1u, symp_gain, sg, wn) * sg;
            symp_gain = sg;
            if ((lowest == 128 && pk < 3e-4f) || (sg == 0.0f && symp_gain == 0.0f))
                symp_clear();                        /* calladas (o Brasa por debajo): ya no gastan */
        }
    }
    w = width_now;                                   /* la apertura cambia muestra a muestra, sin escalones */
    dw = (wn - w) / (float)n;
    for (i = 0; i < n; i++) {
        w += dw;
        l[i] += odd[i] + (1.0f - w) * even[i];
        r[i] += even[i] + (1.0f - w) * odd[i];
    }
    width_now = wn;
}
