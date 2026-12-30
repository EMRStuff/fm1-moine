/* Moine: la batería (DISENO.md 5.4): bombo, caja, platos y percusión. Todo calculado, sin grabaciones. Cuatro voces aparte: no
 * gastan ninguna de las 3 del sinte. Cada sonido tiene una sola rueda, y la rueda recorre unos puntos fijos (las tablas de
 * abajo, para ajustarlos de oído): entre punto y punto, todo cambia poco a poco. La rueda se lee al golpear.
 *
 * Con qué están hechos: una onda seno que cae de tono (el cuerpo del bombo), modos que resuenan solos (ring: la madera, la
 * membrana, el "clic"; dos multiplicaciones por muestra), ruido filtrado, y seis ondas cuadradas que no afinan entre sí (el metal
 * de los platos, como en la 808). Solo desde el audio, salvo g_drum, g_drum_knob (g_knob, desde la 4) y g_drum_sel (el bucle). */
#include "internal.h"

volatile uint8_t g_drum[DRUM_STEPS];                 /* el patrón: un bit por sonido en cada paso */
volatile int g_drum_sel;                             /* el que se escribe en DRM */
static const int DRUM_START[NDRUMS] = {30, 30, 0, 0};   /* de fábrica: bombo y caja digitales con cuerpo, plato cerrado, shaker */

#define DRUM_LEVEL 0.80f                             /* toda la batería frente al sinte */
#define LIFE 7.0f                                    /* cuánto se calcula cada pieza, en veces lo que tarda en caer (-61 dB); lo que
                                                      * quede se apaga en ~2 ms (resid) */

/* ---- las piezas ---------------------------------------------------------------------------------- */
typedef struct { float y1, y2, c1, c2; int32_t left; } ring_t;   /* un modo que suena y se apaga solo: y = c1 y1 - c2 y2; left:
                                                      * las muestras que le quedan: callado no gasta */
typedef struct { float f, t, a; } mode_t_;           /* su frecuencia (Hz), lo que tarda en caer (s) y su fuerza */
typedef struct { float lo, bd, f, q; } filt_t;       /* un filtro de estado (Chamberlin): paso alto y paso banda */

static float rate_d = 44100.0f;
static uint32_t rnd_d = 0x1234567u;
static float noise_buf[256];
static int32_t life[NDRUMS];                         /* muestras que le quedan (0: callado) */
static float last_y[NDRUMS], resid;                  /* al golpear encima o al acabar: lo que sonaba, apagándose en ~2 ms (sin clic) */
static int32_t resid_n;                              /* lo que le queda a eso */
#define RESID_N 512
static float mix[256];

static float voz[256];                               /* el sonido que se está calculando */

static float decay_of(float t)                       /* lo que baja en cada muestra (m_expf no afina tan cerca de 1) */
{
    float x = 1.0f / (t * rate_d);
    return 1.0f - x * (1.0f - x * (0.5f - x * (1.0f / 6.0f)));
}
static int32_t life_of(float t) { return (int32_t)(LIFE * t * rate_d); }

static void ring_hit(ring_t *r, const mode_t_ *m)    /* golpear: se suma a lo que ya vibre, desde cero (sin clic) */
{
    float w = 2.0f * M_PI_F * m_clampf(m->f, 20.0f, 16000.0f) / rate_d, d = decay_of(m->t);
    r->c1 = 2.0f * d * m_cosf(w);
    r->c2 = d * d;
    r->y2 -= m->a * m_sinf(w) / d;
    r->left = life_of(m->t);
}
static void rings_run(ring_t *r, int k, uint32_t n)  /* SUMA k modos en voz */
{
    for (; k > 0; k--, r++) {
        float a = r->y1, b = r->y2, c1 = r->c1, c2 = r->c2;
        uint32_t i;
        if (r->left <= 0)
            continue;
        for (i = 0; i + 1 < n; i += 2) {             /* (de dos en dos: sin mover el estado) */
            b = c1 * a - c2 * b;
            voz[i] += b;
            a = c1 * b - c2 * a;
            voz[i + 1] += a;
        }
        if (i < n) {
            float y = c1 * a - c2 * b;
            voz[i] += y;
            b = a;
            a = y;
        }
        r->left -= (int32_t)n;
        if (r->left <= 0)
            a = b = 0.0f;
        r->y1 = a;
        r->y2 = b;
    }
}

static void filt_set(filt_t *s, float hz, float q)
{
    s->f = 2.0f * m_sinf(M_PI_F * m_clampf(hz, 20.0f, 7300.0f) / rate_d);
    s->q = q;
}

/* las tablas: k filas (los puntos de la rueda, de izquierda a derecha) de n valores. x, 0..1. Entre punto y punto, en escala
 * de oído (multiplicando) si los dos valores son positivos; si no, en línea recta */
static void morph(const float *tab, int k, int n, float x, float *out)
{
    float p = x * (float)(k - 1), t;
    int i = (int)p, j;
    if (i > k - 2) i = k - 2;
    t = p - (float)i;
    for (j = 0; j < n; j++) {
        float a = tab[i * n + j], b = tab[(i + 1) * n + j];
        out[j] = t <= 0.0f ? a : t >= 1.0f ? b : a > 0.0f && b > 0.0f ? a * m_exp2f(t * m_log2_fine(b / a)) : a + (b - a) * t;
    }
}

/* ---- BOMBO: 808 redondo -> con cuerpo -> acústico, con membrana --------------------------------------
 * Sin nota (Alberto, 30/12/2026): el tono es el mismo en toda la rueda y no se queda quieto en ninguna nota, baja un poco mientras
 * se apaga (KICK_LOW + KICK_FALL: de 1,14 a 0,88 veces KICK_HZ). Los modos, cortos y flojos: que no resuenen */
#define KICK_HZ 50.0f
#define KICK_LOW 0.88f
#define KICK_FALL 0.26f
enum { K_SWEEP, K_TSW, K_TAMP, K_H2, K_H3, K_N, K_TN, K_LEV, K_M0, K_NP = K_M0 + 9 };
static const float KICK[3][K_NP] = {
    /* caída en s    dura   2.º   3.º    ruido  dura   nivel | color (900 Hz)         | pecho                | membrana */
    {2.6f, 0.014f, 0.150f, 0.11f, 0.05f, 0.03f, 0.005f, 0.88f, 900.0f, 0.005f, 0.24f, 150.0f, 0.014f, 0.10f, 270.0f, 0.009f, 0.03f},
    {2.8f, 0.013f, 0.100f, 0.11f, 0.05f, 0.06f, 0.005f, 0.88f, 900.0f, 0.005f, 0.26f, 150.0f, 0.016f, 0.16f, 270.0f, 0.011f, 0.08f},
    {2.6f, 0.012f, 0.062f, 0.09f, 0.04f, 0.11f, 0.006f, 0.86f, 900.0f, 0.004f, 0.24f, 150.0f, 0.020f, 0.24f, 270.0f, 0.014f, 0.15f},
};
static struct { float ph, sw, fall, e, de, amp, damp, h2, h3, n, dn, lp, was; int32_t nleft; int pend; ring_t r[3]; } kick;

static void kick_hit(float x)
{
    float p[K_NP], t;
    int i;
    morph(KICK[0], 3, K_NP, x, p);
    kick.ph = kick.was = 0.0f;
    kick.pend = 0;
    kick.sw = p[K_SWEEP]; kick.fall = KICK_FALL / p[K_LEV];
    kick.e = 1.0f; kick.de = decay_of(p[K_TSW]);
    kick.amp = p[K_LEV]; kick.damp = decay_of(p[K_TAMP]);
    kick.h2 = p[K_H2]; kick.h3 = p[K_H3];
    kick.n = p[K_N]; kick.dn = decay_of(p[K_TN]);
    for (i = 0; i < 3; i++) {
        mode_t_ m = {p[K_M0 + 3 * i], p[K_M0 + 3 * i + 1], p[K_M0 + 3 * i + 2]};
        ring_hit(&kick.r[i], &m);
    }
    t = p[K_TAMP] > p[K_M0 + 7] ? p[K_TAMP] : p[K_M0 + 7];
    life[D_KICK] = life_of(t);
    kick.nleft = life_of(p[K_TN]);
}

typedef struct { float ph, e, amp, f0, fs, fa, de, damp, h2, h3; } body_t;
static inline float body_next(body_t *k)
{
    float t = 2.0f * k->ph, s, s2, y;
    if (t > 1.0f) t -= 2.0f;                         /* seno sin tabla: la parábola corregida, -1..1 */
    s = 4.0f * t * (1.0f - (t < 0.0f ? -t : t));
    s = s * (0.775f + 0.225f * (s < 0.0f ? -s : s));
    s2 = s * s;
    /* el 2.º y el 3.er armónico, exactos (no es distorsión): se oye también sin cascos */
    y = k->amp * (s + k->h3 * s * (3.0f - 4.0f * s2) + k->h2 * (1.0f - 2.0f * s2) * (1.0f - k->e));
    k->ph += k->f0 + k->fs * k->e + k->fa * k->amp;
    if (k->ph >= 1.0f) k->ph -= 1.0f;
    k->e *= k->de;
    k->amp *= k->damp;
    return y;
}

/* el cuerpo es muy grave: se calcula una muestra de cada dos, y la de en medio es la media (la mitad de gasto) */
static void kick_run(uint32_t n)
{
    float hz = 2.0f * KICK_HZ / rate_d;
    body_t k = {kick.ph, kick.e, kick.amp, hz * KICK_LOW, hz * kick.sw, hz * kick.fall, kick.de * kick.de,
                kick.damp * kick.damp, kick.h2, kick.h3};
    float was = kick.was, y;
    uint32_t i = 0;
    if (kick.pend) {                                 /* la que quedó calculada al final del trozo anterior */
        voz[i++] = was;
        kick.pend = 0;
    }
    for (; i + 1u < n; i += 2) {
        y = body_next(&k);
        voz[i] = 0.5f * (was + y);
        voz[i + 1u] = was = y;
    }
    if (i < n) {
        y = body_next(&k);
        voz[i] = 0.5f * (was + y);
        was = y;
        kick.pend = 1;
    }
    kick.ph = k.ph; kick.e = k.e; kick.amp = k.amp; kick.was = was;
    if (kick.nleft > 0) {                            /* la maza: un soplo muy corto */
        float nz = kick.n, lp = kick.lp;
        for (i = 0; i < n; i++) {
            lp += 0.35f * (noise_buf[i] * nz - lp);
            nz *= kick.dn;
            voz[i] += lp;
        }
        kick.n = nz; kick.lp = lp;
        kick.nleft -= (int32_t)n;
    }
    rings_run(kick.r, 3, n);
}

/* ---- CAJA: 808 / 909, con clic -> acústica seca, acartonada -> acústica abierta ---------------------- */
enum { S_NA, S_NT, S_SA, S_HP, S_LP, S_M0, S_NP = S_M0 + 12 };
static const float SNARE[3][S_NP] = {
    /* bordón dura  golpe  desde    hasta  | membrana              | 2.º modo             | clic / cartón        | clic / caja */
    {0.34f, 0.060f, 0.16f, 1900.0f, 0.90f, 185.0f, 0.045f, 0.38f, 330.0f, 0.032f, 0.26f, 1250.0f, 0.005f, 0.30f, 2500.0f, 0.003f, 0.20f},
    {0.36f, 0.036f, 0.50f, 850.0f, 0.45f, 208.0f, 0.030f, 0.40f, 340.0f, 0.024f, 0.26f, 540.0f, 0.016f, 0.34f, 880.0f, 0.011f, 0.22f},
    {0.36f, 0.105f, 0.40f, 1050.0f, 0.62f, 182.0f, 0.095f, 0.32f, 290.0f, 0.075f, 0.18f, 392.0f, 0.055f, 0.14f, 484.0f, 0.042f, 0.10f},
};
static struct { float na, dn, sa, ds, lp, k; filt_t f; int32_t nleft; ring_t r[4]; } snare;

static void snare_hit(float x)
{
    float p[S_NP], t;
    int i;
    morph(SNARE[0], 3, S_NP, x, p);
    snare.na = p[S_NA]; snare.dn = decay_of(p[S_NT]);
    snare.sa = p[S_SA]; snare.ds = decay_of(0.006f);
    snare.k = p[S_LP];
    filt_set(&snare.f, p[S_HP], 1.1f);
    for (i = 0; i < 4; i++) {
        mode_t_ m = {p[S_M0 + 3 * i], p[S_M0 + 3 * i + 1], p[S_M0 + 3 * i + 2]};
        ring_hit(&snare.r[i], &m);
    }
    t = p[S_NT] > p[S_M0 + 1] ? p[S_NT] : p[S_M0 + 1];
    life[D_SNARE] = life_of(t);
    snare.nleft = life_of(p[S_NT]);
}

static void snare_run(uint32_t n)
{
    uint32_t i;
    if (snare.nleft > 0) {                           /* el bordón */
        float na = snare.na, sa = snare.sa, lp = snare.lp, k = snare.k, dn = snare.dn, ds = snare.ds;
        filt_t f = snare.f;
        for (i = 0; i < n; i++) {
            float h;
            lp += k * (noise_buf[i] - lp);
            f.lo += f.f * f.bd;
            h = lp - f.lo - f.q * f.bd;
            f.bd += f.f * h;
            voz[i] = (h + 0.5f * f.bd) * (na + sa);
            na *= dn;
            sa *= ds;
        }
        snare.na = na; snare.sa = sa; snare.lp = lp; snare.f = f;
        snare.nleft -= (int32_t)n;
    } else
        for (i = 0; i < n; i++)
            voz[i] = 0.0f;
    rings_run(snare.r, 4, n);
}

/* ---- PLATOS: cerrado -> ride -> abierto -> crash ------------------------------------------------------ */
enum { H_T, H_HP, H_M, H_N, H_S, H_R0, H_NP = H_R0 + 9 };
static const float HAT[4][H_NP] = {
    /* dura  desde    metal  ruido  golpe | las tres campanas del ride */
    {0.022f, 7000.0f, 0.15f, 0.14f, 0.20f, 3150.0f, 0.010f, 0.01f, 4870.0f, 0.010f, 0.01f, 6320.0f, 0.010f, 0.01f},
    {0.280f, 5600.0f, 0.06f, 0.05f, 0.55f, 3150.0f, 0.260f, 0.09f, 4870.0f, 0.200f, 0.07f, 6320.0f, 0.140f, 0.05f},
    {0.150f, 6200.0f, 0.15f, 0.16f, 0.20f, 3300.0f, 0.120f, 0.02f, 5000.0f, 0.100f, 0.02f, 6500.0f, 0.080f, 0.02f},
    {0.520f, 3300.0f, 0.07f, 0.24f, 0.70f, 2700.0f, 0.400f, 0.03f, 4300.0f, 0.320f, 0.03f, 5900.0f, 0.240f, 0.02f},
};
static const float HAT_HZ[6] = {263.0f, 390.0f, 474.0f, 670.0f, 692.0f, 1025.0f};
static struct { float e, de, s, ds, m, nz; uint32_t ph[6], inc[6]; filt_t f; int32_t nleft; ring_t r[3]; } hat;

static void hat_hit(float x)
{
    float p[H_NP], t;
    int i;
    morph(HAT[0], 4, H_NP, x, p);
    hat.e = 1.0f; hat.de = decay_of(p[H_T]);
    hat.s = p[H_S]; hat.ds = decay_of(0.012f);
    hat.m = p[H_M] * (1.0f / 6.0f) * 2.0f; hat.nz = p[H_N];
    filt_set(&hat.f, p[H_HP], 0.9f);
    for (i = 0; i < 6; i++)
        hat.inc[i] = (uint32_t)(HAT_HZ[i] / rate_d * 4294967296.0f);
    for (i = 0; i < 3; i++) {
        mode_t_ m = {p[H_R0 + 3 * i], p[H_R0 + 3 * i + 1], p[H_R0 + 3 * i + 2]};
        ring_hit(&hat.r[i], &m);
    }
    t = p[H_T] > p[H_R0 + 1] ? p[H_T] : p[H_R0 + 1];
    life[D_HAT] = life_of(t);
    hat.nleft = life_of(p[H_T]);
}

static void hat_run(uint32_t n)
{
    uint32_t i;
    if (hat.nleft > 0) {
        float e = hat.e, s = hat.s, de = hat.de, ds = hat.ds, m = hat.m, nz = hat.nz;
        uint32_t p0 = hat.ph[0], p1 = hat.ph[1], p2 = hat.ph[2], p3 = hat.ph[3], p4 = hat.ph[4], p5 = hat.ph[5];
        const uint32_t *inc = hat.inc;
        filt_t f = hat.f;
        for (i = 0; i < n; i++) {
            float h;
            int32_t q;
            p0 += inc[0]; p1 += inc[1]; p2 += inc[2]; p3 += inc[3]; p4 += inc[4]; p5 += inc[5];
            q = 3 - (int32_t)((p0 >> 31) + (p1 >> 31) + (p2 >> 31) + (p3 >> 31) + (p4 >> 31) + (p5 >> 31));
            f.lo += f.f * f.bd;
            h = (float)q * m + noise_buf[i] * nz - f.lo - f.q * f.bd;
            f.bd += f.f * h;
            voz[i] = h * (e + s);
            e *= de;
            s *= ds;
        }
        hat.ph[0] = p0; hat.ph[1] = p1; hat.ph[2] = p2; hat.ph[3] = p3; hat.ph[4] = p4; hat.ph[5] = p5;
        hat.e = e; hat.s = s; hat.f = f;
        hat.nleft -= (int32_t)n;
    } else
        for (i = 0; i < n; i++)
            voz[i] = 0.0f;
    rings_run(hat.r, 3, n);
}

/* ---- PERCUSIÓN: shaker -> semillas con madera -> caja china -> conga ------------------------------------ */
enum { P_NA, P_NT, P_AT, P_BP, P_R0, P_NP = P_R0 + 6 };
static const float PERC[4][P_NP] = {
    /* ruido dura    entra    centro  | tono                    | 2.º tono */
    {0.52f, 0.042f, 0.0100f, 6500.0f, 3000.0f, 0.008f, 0.01f, 5200.0f, 0.006f, 0.01f},
    {0.48f, 0.026f, 0.0030f, 4700.0f, 2150.0f, 0.014f, 0.20f, 3500.0f, 0.010f, 0.11f},
    {0.16f, 0.007f, 0.0004f, 2600.0f, 1040.0f, 0.030f, 0.46f, 1610.0f, 0.018f, 0.20f},
    {0.24f, 0.007f, 0.0004f, 1300.0f, 212.0f, 0.130f, 0.60f, 338.0f, 0.050f, 0.18f},
};
static struct { float e, de, a, ka, nz; filt_t f; int32_t nleft; ring_t r[2]; } perc;

static void perc_hit(float x)
{
    float p[P_NP], t;
    int i;
    morph(PERC[0], 4, P_NP, x, p);
    perc.nz = p[P_NA]; perc.e = 1.0f; perc.de = decay_of(p[P_NT]);
    perc.a = 0.0f; perc.ka = 1.0f - decay_of(p[P_AT]);
    filt_set(&perc.f, p[P_BP], 0.7f);
    for (i = 0; i < 2; i++) {
        mode_t_ m = {p[P_R0 + 3 * i], p[P_R0 + 3 * i + 1], p[P_R0 + 3 * i + 2]};
        ring_hit(&perc.r[i], &m);
    }
    t = p[P_NT] > p[P_R0 + 1] ? p[P_NT] : p[P_R0 + 1];
    life[D_PERC] = life_of(t);
    perc.nleft = life_of(p[P_NT] + p[P_AT]);
}

static void perc_run(uint32_t n)
{
    uint32_t i;
    if (perc.nleft > 0) {
        float e = perc.e, at = perc.a, de = perc.de, ka = perc.ka, nz = perc.nz;
        filt_t f = perc.f;
        for (i = 0; i < n; i++) {
            f.lo += f.f * f.bd;
            f.bd += f.f * (noise_buf[i] - f.lo - f.q * f.bd);
            at += ka * (1.0f - at);
            voz[i] = f.bd * nz * e * at;
            e *= de;
        }
        perc.e = e; perc.a = at; perc.f = f;
        perc.nleft -= (int32_t)n;
    } else
        for (i = 0; i < n; i++)
            voz[i] = 0.0f;
    rings_run(perc.r, 2, n);
}

/* ---- hacia fuera ---------------------------------------------------------------------------------- */
static void still(int d)                             /* callado del todo: el siguiente golpe parte de cero */
{
    int i;
    life[d] = 0;
    if (last_y[d] != 0.0f) {
        resid += last_y[d];
        resid_n = RESID_N;
    }
    last_y[d] = 0.0f;
#define CLR(v, k) for (i = 0; i < (k); i++) (v).r[i].y1 = (v).r[i].y2 = 0.0f, (v).r[i].left = 0
    if (d == D_KICK) { CLR(kick, 3); kick.lp = 0.0f; }
    else if (d == D_SNARE) { CLR(snare, 4); snare.lp = snare.f.lo = snare.f.bd = 0.0f; }
    else if (d == D_HAT) { CLR(hat, 3); hat.f.lo = hat.f.bd = 0.0f; }
    else { CLR(perc, 2); perc.f.lo = perc.f.bd = 0.0f; }
#undef CLR
}

void drums_silence(void)
{
    int d;
    for (d = 0; d < NDRUMS; d++)
        still(d);
    resid = 0.0f;                                    /* (el pánico: ya) */
    resid_n = 0;
}

void drums_default(void)                             /* de fábrica: patrón vacío (moine.c, default_sound) */
{
    int i;
    for (i = 0; i < DRUM_STEPS; i++)
        g_drum[i] = 0u;
    for (i = 0; i < NDRUMS; i++)
        g_drum_knob[i] = DRUM_START[i];
}

void drums_init(uint32_t sample_rate)
{
    rate_d = (float)sample_rate;
    rnd_d = 0x1234567u;
    drums_silence();
}

void drums_hit(int d)
{
    float x;
    if (d < 0 || d >= NDRUMS)
        return;
    x = knob_now(NKNOBS + d) * 0.01f;                /* con su vaivén y su LFO */
    if (life[d])
        still(d);                                    /* encima de otro golpe: el de antes se corta (sin clic) */
    if (d == D_KICK) kick_hit(x);
    else if (d == D_SNARE) snare_hit(x);
    else if (d == D_HAT) hat_hit(x);
    else perc_hit(x);
}

void drums_render(float *l, float *r, uint32_t n)    /* SUMA n muestras (n <= 256), igual a los dos lados */
{
    static void (*const RUN[NDRUMS])(uint32_t) = {kick_run, snare_run, hat_run, perc_run};
    uint32_t i, z = rnd_d;
    int d;
    if (!(life[0] | life[1] | life[2] | life[3]) && resid_n <= 0)
        return;                                      /* callada: no gasta nada */
    for (i = 0; i < n; i++) {
        z = z * 1664525u + 1013904223u;
        noise_buf[i] = (float)(int32_t)z * (1.0f / 2147483648.0f);
        mix[i] = 0.0f;
    }
    rnd_d = z;
    for (d = 0; d < NDRUMS; d++) {
        if (!life[d])
            continue;
        RUN[d](n);
        for (i = 0; i < n; i++)
            mix[i] += voz[i];
        last_y[d] = voz[n - 1u];
        life[d] -= (int32_t)n;
        if (life[d] <= 0)
            still(d);
    }
    if (resid_n > 0) {
        for (i = 0; i < n; i++) {
            mix[i] += resid;
            resid *= 0.97f;
        }
        resid_n -= (int32_t)n;
        if (resid_n <= 0)
            resid = 0.0f;
    }
    for (i = 0; i < n; i++) {
        float y = mix[i] * DRUM_LEVEL;
        l[i] += y;
        r[i] += y;
    }
}
