/* Moine: la pantalla de Instrumento. Portada 1:1 del <script> de docs/referencia/pantalla-v16.html (la
 * referencia que manda): mismos nombres, mismas constantes y mismo orden, para poder comparar línea a línea.
 * Las líneas de la referencia van en los comentarios "ref:".
 *
 * ORDEN 1: la figura y la cámara. ORDEN 2: las notas (play, branch, advance y su parte de render).
 * Cambios obligados, sin efecto en lo que se ve:
 *   - Math.random -> m_rand() con semilla (scene_seed: para repetir capturas).
 *   - Las listas de la referencia (notes, strs, hist, PE) son tablas de tamaño fijo (sin malloc). notes y strs:
 *     4 como mucho, como en la referencia; hist: HIST_MAX (si se llenara, se pierde la más vieja).
 *   - tm y spin crecen sin parar; en float perderían precisión al cabo de horas. tm se guarda como una fase
 *     por cada frecuencia que la usa (tmw(), siempre entre 0 y 2π) y spin da la vuelta cada 2π: los senos y
 *     cosenos salen iguales que en la referencia.
 * Fuera (solo de la maqueta): beat (notas de demostración), los botones, tour y prefers-reduced-motion. */
#include "internal.h"

#define PI M_PI_F
#define T (2.0f * PI)
static const float CX = 120.0f, CY = 94.0f;
/* los relojes de las ruedas: la referencia los pone en y = 213; aquí 6 px más arriba, para que no toquen la tira
 * de abajo (el recuadro JAM/CUR y el grid, DISENO.md 4.8; Alberto, 22/12/2026) */
#define CLOCK_Y 207.0f
/* el arco de lo que se mueve solo (el vaivén; Alberto, 27/12/2026): una línea fina en el color del theme, por fuera del reloj,
 * de donde a donde va la aguja. Se abre y se cierra desde la aguja */
#define ARC_R 19.5f
#define ARC_W 1.6f
#define TIP_R 8.0f                                   /* desde dónde es la punta de la aguja (acaba en 14) */
#define ARC_MIN 0.02f                                /* más corto, no se dibuja */
#define STR_LEN_MIN 0.7f                             /* la cuerda con Materia al 0 %: el 70 % de su largo al 25 % */
/* ref: C=[255,140,226],HI=[255,226,247]; aquí, los del theme elegido (theme.h; el rosa es el de la referencia) */
#define C (THEMES[g_theme].c)
#define HI (THEMES[g_theme].hi)
static const int E[12][2] = {{4, 0}, {4, 1}, {4, 2}, {4, 3}, {0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 5}, {1, 5}, {2, 5}, {3, 5}};

/* ref: let strs=[],notes=[],last=0,tm=1,spin=.5,beat=1.5,prev=-1,c1=X[0],cam=X[0],tour=0; */
static float X[4];                                   /* las ruedas suavizadas, 0..1 */
static float needle[4];                              /* las agujas: como X, pero la que lleva el LFO, sin suavizar: si no, iba tarde y corta */
static float arc_lo[4], arc_hi[4];                   /* lo que se ve del arco de cada reloj, 0..1 */
static uint8_t arc_lfo[4];                            /* 1: ese arco es del LFO (blanco), también mientras se cierra */
static float page_x;                                 /* la página del LFO: 0 no, 1 sí, suavizado */
static float raw[4];                                 /* las ruedas tal cual (S[i].value), 0..100 */
static float raw_seen[4];
static float tm, spin, c1, cam, uT, hT;
static uint32_t last;
static uint32_t rnd_state = 0x4D6F696Eu;             /* "Moin" */

/* tm: una fase por frecuencia (tm*w módulo 2π) */
static const float TMW[9] = {0.5f, 0.37f, 0.83f, 0.51f, 1.07f, 0.41f, 0.77f, 0.46f, 0.97f};
static float tm_ph[9];
static float tmw(float w)                            /* = tm*w (módulo 2π) */
{
    int i;
    for (i = 0; i < 9; i++)
        if (TMW[i] == w)
            return tm_ph[i];
    return tm * w;
}

static float m_rand(void)                            /* Math.random: 0 <= x < 1 (xorshift32) */
{
    rnd_state ^= rnd_state << 13;
    rnd_state ^= rnd_state >> 17;
    rnd_state ^= rnd_state << 5;
    return (float)(rnd_state >> 8) * (1.0f / 16777216.0f);
}

/* ---- las notas --------------------------------------------------------------------------------------
 * ref: const NB=[0,1,2,3,4,5].map(v=>E.filter(e=>e.includes(v)).map(e=>e[0]===v?e[1]:e[0]));
 *      const KIND=[null,{leg:.55,w:.3,a:15},{leg:.4,w:.21,a:12},{leg:.28,w:.15,a:9}]; */
static int NB[6][4], NBn[6];
typedef struct { float leg, w, a; } kind_t;
static const kind_t KIND[4] = {{0, 0, 0}, {0.55f, 0.3f, 15.0f}, {0.4f, 0.21f, 12.0f}, {0.28f, 0.15f, 9.0f}};
typedef struct { int8_t a, b; int16_t g; float amp; } hop_t;   /* {a, b, amp} y, en hist, su generación g */
#define CUR_MAX 24                                   /* (6 vértices x 4 vecinos: no caben más aristas con sentido) */
#define HIST_MAX 128
typedef struct {
    int n, g, start, ncur, nhist;
    float k, p;
    uint32_t t;
    hop_t cur[CUR_MAX], hist[HIST_MAX];
} note_t;
typedef struct { int n; float k, at, ph; uint32_t t; } str_t;
static note_t notes[4];
static int nnotes;
static str_t strs[4];
static int nstrs;
static int prev = -1;

/* ref: const cl=x=>Math.max(0,Math.min(1,x)),sm=x=>{x=cl(x);return x*x*(3-2*x)}; */
static float cl(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static float sm(float x) { x = cl(x); return x * x * (3.0f - 2.0f * x); }
static float fminf_(float a, float b) { return a < b ? a : b; }
static float fmaxf_(float a, float b) { return a > b ? a : b; }
static float hypot_(float a, float b) { return m_sqrtf(a * a + b * b); }
static float mround(float x) { return m_floorf(x + 0.5f); }   /* Math.round */

/* ref: const MAP=M=>M<.25?0:(M-.25)/.75; ... const UNF=()=>sm(uT); ... const VOL=()=>sm(hT); */
static float MAP(float M) { return M < 0.25f ? 0.0f : (M - 0.25f) / 0.75f; }
static float UNF(void) { return sm(uT); }
static float VOL(void) { return sm(hT); }

/* ref: const tint=(k,l)=>'rgb('+C.map((c,i)=>Math.round(Math.min(255,c*k+(HI[i]-c*k)*l))).join(',')+')'; */
static void tint(float k, float l, int *rgb)
{
    int i;
    for (i = 0; i < 3; i++) {
        float v = fminf_(255.0f, (float)C[i] * k + ((float)HI[i] - (float)C[i] * k) * l);
        int r = (int)mround(v);
        rgb[i] = r < 0 ? 0 : r > 255 ? 255 : r;
    }
}

static int rnd(int n) { return (int)m_floorf(m_rand() * (float)n); }   /* ref: rnd=n=>Math.floor(Math.random()*n) */
static float G(float x, float sg) { return m_expf(-x * x / (2.0f * sg * sg)); }

/* ref: const wave=(x,h)=>h*(-.22*G(x+.22,.08)+G(x,.085)-.4*G(x-.22,.09)+.16*G(x-.75,.16))+(1-h)*.7*G(x,.4); */
static float wave(float x, float h)
{
    return h * (-0.22f * G(x + 0.22f, 0.08f) + G(x, 0.085f) - 0.4f * G(x - 0.22f, 0.09f) + 0.16f * G(x - 0.75f, 0.16f)) +
           (1.0f - h) * 0.7f * G(x, 0.4f);
}

/* ref: function branch(list,cap,dec){const m=MAP(X[0]),w=[1,sm(m*2),sm(m*2-1)],div=Math.pow(1+w[1]*w[1]+w[2]*w[2],.38),
 *      out=new Map();for(const q of list)shuffle(NB[q.b].filter(v=>v!==q.a&&(v!==5||VOL()>.5))).slice(0,3).forEach((v,i)=>{
 *      const a=q.amp*dec*w[i]/div;if(a<.11)return;const key=q.b*6+v,o=out.get(key);if(o)o.amp=Math.min(cap,Math.hypot(o.amp,a));
 *      else out.set(key,{a:q.b,b:v,amp:Math.min(cap,a)})});return[...out.values()]} */
static int branch(const hop_t *list, int nlist, float cap, float dec, hop_t *out)
{
    float m = MAP(X[0]), w[3], div;
    int nout = 0, li;
    w[0] = 1.0f; w[1] = sm(m * 2.0f); w[2] = sm(m * 2.0f - 1.0f);
    div = m_powf(1.0f + w[1] * w[1] + w[2] * w[2], 0.38f);
    for (li = 0; li < nlist; li++) {
        const hop_t *q = &list[li];
        int cand[4], nc = 0, i, j, t;
        for (i = 0; i < NBn[q->b]; i++) {            /* filter */
            int v = NB[q->b][i];
            if (v != q->a && (v != 5 || VOL() > 0.5f))
                cand[nc++] = v;
        }
        for (i = nc - 1; i > 0; i--) {               /* shuffle (ref: for(let i=a.length-1;i>0;i--){const j=rnd(i+1);...}) */
            j = rnd(i + 1);
            t = cand[i]; cand[i] = cand[j]; cand[j] = t;
        }
        for (i = 0; i < nc && i < 3; i++) {          /* slice(0,3).forEach */
            int v = cand[i], o;
            float a = q->amp * dec * w[i] / div;
            if (a < 0.11f)
                continue;
            for (o = 0; o < nout; o++)
                if (out[o].a == q->b && out[o].b == v)
                    break;
            if (o < nout)
                out[o].amp = fminf_(cap, hypot_(out[o].amp, a));
            else if (nout < CUR_MAX) {
                out[nout].a = (int8_t)q->b;
                out[nout].b = (int8_t)v;
                out[nout].g = 0;
                out[nout].amp = fminf_(cap, a);
                nout++;
            }
        }
    }
    return nout;
}

static void hist_push(note_t *o, const hop_t *q, int g)
{
    if (o->nhist >= HIST_MAX) {                      /* (lleno: fuera la más vieja) */
        int i;
        for (i = 1; i < o->nhist; i++)
            o->hist[i - 1] = o->hist[i];
        o->nhist--;
    }
    o->hist[o->nhist] = *q;
    o->hist[o->nhist].g = (int16_t)g;
    o->nhist++;
}

/* ref: function play(n,k,now){if(UNF()<.5){strs.push({n,k,t:now,at:.22+Math.random()*.56,ph:Math.random()*T});
 *      if(strs.length>4)strs.shift();return}let s;do s=rnd(6);while(s===prev||(s===5&&VOL()<.5));prev=s;
 *      const o={n,k,t:now,g:0,start:s,cur:branch([{a:-1,b:s,amp:k}],k,1),hist:[]};o.cur.forEach(q=>o.hist.push({...q,g:0}));
 *      notes.push(o);if(notes.length>4)notes.shift()} */
static void play(int n, float k, uint32_t now)
{
    int s, i;
    hop_t first;
    note_t *o;
    if (UNF() < 0.5f) {
        str_t *z;
        if (nstrs == 4) {
            for (i = 1; i < 4; i++) strs[i - 1] = strs[i];
            nstrs--;
        }
        z = &strs[nstrs++];
        z->n = n; z->k = k; z->t = now;
        z->at = 0.22f + m_rand() * 0.56f;
        z->ph = m_rand() * T;
        return;
    }
    do s = rnd(6); while (s == prev || (s == 5 && VOL() < 0.5f));
    prev = s;
    if (nnotes == 4) {
        for (i = 1; i < 4; i++) notes[i - 1] = notes[i];
        nnotes--;
    }
    o = &notes[nnotes++];
    o->n = n; o->k = k; o->t = now; o->g = 0; o->start = s; o->p = 0.0f; o->nhist = 0;
    first.a = -1; first.b = (int8_t)s; first.g = 0; first.amp = k;
    o->ncur = branch(&first, 1, k, 1.0f, o->cur);
    for (i = 0; i < o->ncur; i++)
        hist_push(o, &o->cur[i], 0);
}

/* ---- render(now) ---------------------------------------------------------------------------------- */
/* ref: function advance(now){const dec=.5+.4*X[2],tail=.22+.4*X[2];notes=notes.filter(o=>{const p=(now-o.t)/1000/KIND[o.n].leg;
 *      while(o.g+1<=p&&o.cur.length){o.g++;o.cur=branch(o.cur,o.k*Math.pow(dec,o.g),dec);o.cur.forEach(q=>o.hist.push({...q,g:o.g}))}
 *      o.p=p;o.hist=o.hist.filter(q=>p-q.g-1<tail*4);return o.hist.length});return tail} */
static float advance(uint32_t now)
{
    float dec = 0.5f + 0.4f * X[2], tail = 0.22f + 0.4f * X[2];
    int i, j, keep = 0;
    for (i = 0; i < nnotes; i++) {
        note_t *o = &notes[i];
        float p = (float)(now - o->t) / 1000.0f / KIND[o->n].leg;
        int nh = 0;
        while ((float)(o->g + 1) <= p && o->ncur) {
            hop_t nxt[CUR_MAX];
            int nn;
            o->g++;
            nn = branch(o->cur, o->ncur, o->k * m_powf(dec, (float)o->g), dec, nxt);
            for (j = 0; j < nn; j++) o->cur[j] = nxt[j];
            o->ncur = nn;
            for (j = 0; j < nn; j++) hist_push(o, &o->cur[j], o->g);
        }
        o->p = p;
        for (j = 0; j < o->nhist; j++)
            if (p - (float)o->hist[j].g - 1.0f < tail * 4.0f)
                o->hist[nh++] = o->hist[j];
        o->nhist = nh;
        if (nh) {
            if (keep != i) notes[keep] = *o;
            keep++;
        }
    }
    nnotes = keep;
    return tail;
}

typedef struct { float x, amp; int8_t n, rev, e; } pe_t;   /* ref: {x,amp,K,rev} (K = KIND[n]); e: la arista */
#define PE_MAX (4 * HIST_MAX)
static pe_t pe[PE_MAX];
static int16_t pe_idx[PE_MAX];
static int npe, pe_n[12], pe_at[12];

/* arriba, en la página del LFO, lo que mueven sus ruedas: la subdivisión (SELECT, en blanco, donde el tempo), la fase en grados
 * (ALGORITHM, en el color del theme, donde el swing) y la onda (PRESETS), pequeña y junto a las barras para que la figura no
 * la toque: una vuelta entera, corrida con la fase, y un punto por donde va */
#define WAVE_X0 176.0f
#define WAVE_W 34.0f
#define WAVE_Y 15.0f
#define WAVE_H 4.0f
static void lfo_draw(void)
{
    static const char *const DIV[LFO_DIVS] = {"4/1", "2/1", "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16"};
    float xy[2 * 49], ph = (float)g_lfo_phase[LFO_SEEN] / 360.0f, u = lfo_turn(LFO_SEEN);
    int i, n = 0, deg = g_lfo_phase[LFO_SEEN], shape = g_lfo_shape[LFO_SEEN];
    const char *div = DIV[g_lfo_div[LFO_SEEN]];
    char t[4] = {(char)('0' + deg / 100), (char)('0' + deg / 10 % 10), '0', 0};
    while (div[n]) n++;
    dl_label(9, div, 255, 255, 255);
    n = 9 + 8 * n + 4;                               /* (el tempo empieza en 9; cada carácter, 8) */
    dl_label(n, t, THEME_R, THEME_G, THEME_B);
    dl_arc((float)n + 28.0f, 11.5f, 1.7f, 0.0f, 6.28f, 1.0f, THEME_R, THEME_G, THEME_B);   /* el signo de grados */
    if (g_debug)
        return;                                      /* ahí van las cifras de depuración */
    for (i = 0; i <= 48; i++) {
        xy[2 * i] = WAVE_X0 + WAVE_W * (float)i / 48.0f;
        xy[2 * i + 1] = WAVE_Y - WAVE_H * lfo_wave((float)i / 48.0f + ph, shape);
    }
    dl_poly(xy, 49, 1.4f, THEME_R, THEME_G, THEME_B, 1.0f);
    dl_disc(WAVE_X0 + WAVE_W * u, WAVE_Y - WAVE_H * lfo_wave(u + ph, shape), 2.0f, 255, 255, 255, 1.0f);
}

static void render(uint32_t now)
{
    float P[6][3], v[6][3], U, m, r, H, h, q, el, tl, ro, az, D, R;
    float ct, st, ca, sa, cv, sv, cr, sr;
    float VL[6] = {0}, WL[6] = {0};
    float zsort[12];
    int order[12], i, j, col[3];
    float tail = advance(now);
    dl_begin();                                      /* ref: g.fillStyle='#000';g.fillRect(0,0,240,240); */

    /* ref: const U=UNF(),m=MAP(X[0]),r=1.25-.3*m-.42*m*m,H=VOL(),h=(.16+1.55*m-.5*m*m)*U*H,v=[...]; */
    U = UNF(); m = MAP(X[0]); r = 1.25f - 0.3f * m - 0.42f * m * m; H = VOL();
    h = (0.16f + 1.55f * m - 0.5f * m * m) * U * H;
    v[0][0] = r;  v[0][1] = 0; v[0][2] = 0;
    v[1][0] = 0;  v[1][1] = 0; v[1][2] = r * U;
    v[2][0] = -r; v[2][1] = 0; v[2][2] = 0;
    v[3][0] = 0;  v[3][1] = 0; v[3][2] = -r * U;
    v[4][0] = 0;  v[4][1] = h; v[4][2] = 0;
    v[5][0] = 0;  v[5][1] = -h; v[5][2] = 0;

    /* ref: const q=MAP(cam),el=1.5-2.32*q+.44*q*q+.045*Math.sin(tm*.5),tl=.3*Math.sin(Math.PI*q)+.08*q,ro=.5*q*q,
     *      az=spin+(Math.round(spin/Math.PI)*Math.PI-spin)*(1-U)+1.1*q,D=5.6-2.4*q,R=68+10*Math.sin(Math.PI*q)+5*q*q; */
    q = MAP(cam);
    el = 1.5f - 2.32f * q + 0.44f * q * q + 0.045f * m_sinf(tmw(0.5f));
    tl = 0.3f * m_sinf(PI * q) + 0.08f * q;
    ro = 0.5f * q * q;
    az = spin + (mround(spin / PI) * PI - spin) * (1.0f - U) + 1.1f * q;
    D = 5.6f - 2.4f * q;
    R = 68.0f + 10.0f * m_sinf(PI * q) + 5.0f * q * q;
    ct = m_cosf(tl); st = m_sinf(tl); ca = m_cosf(az); sa = m_sinf(az);
    cv = m_cosf(el); sv = m_sinf(el); cr = m_cosf(ro); sr = m_sinf(ro);

    /* ref: const P=v.map(([x,y,z])=>{const a=x*ct-y*st,b=x*st+y*ct,c=a*ca+z*sa,d=z*ca-a*sa,Y=b*cv-d*sv,Z=b*sv+d*cv,
     *      f=D/(D-Z)*R;return[CX+(c*cr+Y*sr)*f,CY-(Y*cr-c*sr)*f,Z]}); */
    for (i = 0; i < 6; i++) {
        float x = v[i][0], y = v[i][1], z = v[i][2];
        float a = x * ct - y * st, b = x * st + y * ct, c = a * ca + z * sa, d = z * ca - a * sa;
        float Y = b * cv - d * sv, Z = b * sv + d * cv, f = D / (D - Z) * R;
        P[i][0] = CX + (c * cr + Y * sr) * f;
        P[i][1] = CY - (Y * cr - c * sr) * f;
        P[i][2] = Z;
    }
    /* ref: if(U<1){const sc=.87+.13*U;P.forEach(p=>{p[0]=CX+(p[0]-CX)*sc;p[1]=CY+(p[1]-CY)*sc})} */
    if (U < 1.0f) {
        float sc = 0.87f + 0.13f * U;
        for (i = 0; i < 6; i++) {
            P[i][0] = CX + (P[i][0] - CX) * sc;
            P[i][1] = CY + (P[i][1] - CY) * sc;
        }
    }
    /* la cuerda más corta con Materia baja (no es de la referencia; Alberto, 22/12/2026): de Materia 0 % a 25 %,
     * los dos extremos (P[0] y P[2]) se acercan a su punto medio, en línea recta con la rueda (suavizada, X[0]):
     * al 0 %, STR_LEN_MIN del largo; al 25 %, el largo de siempre (sin salto al abrirse en placa). Antes del
     * temblor de los extremos y de la vibración, que no cambian de tamaño */
    {
        float k = STR_LEN_MIN + (1.0f - STR_LEN_MIN) * cl(X[0] / 0.25f);
        if (k < 1.0f) {
            float mx = (P[0][0] + P[2][0]) * 0.5f, my = (P[0][1] + P[2][1]) * 0.5f;
            P[0][0] = mx + (P[0][0] - mx) * k; P[0][1] = my + (P[0][1] - my) * k;
            P[2][0] = mx + (P[2][0] - mx) * k; P[2][1] = my + (P[2][1] - my) * k;
        }
    }
    /* ref: if(U<1){const f=1-U;P[0][0]+=f*(4*Math.sin(tm*.37+1)+2*Math.sin(tm*.83));P[0][1]+=f*(6*Math.sin(tm*.51)+
     *      3*Math.sin(tm*1.07+2));P[2][0]+=f*(4*Math.sin(tm*.41+2)+2*Math.sin(tm*.77+1));P[2][1]+=f*(6*Math.sin(tm*.46+4)+
     *      3*Math.sin(tm*.97+3))} */
    if (U < 1.0f) {
        float f = 1.0f - U;
        P[0][0] += f * (4.0f * m_sinf(tmw(0.37f) + 1.0f) + 2.0f * m_sinf(tmw(0.83f)));
        P[0][1] += f * (6.0f * m_sinf(tmw(0.51f)) + 3.0f * m_sinf(tmw(1.07f) + 2.0f));
        P[2][0] += f * (4.0f * m_sinf(tmw(0.41f) + 2.0f) + 2.0f * m_sinf(tmw(0.77f) + 1.0f));
        P[2][1] += f * (6.0f * m_sinf(tmw(0.46f) + 4.0f) + 3.0f * m_sinf(tmw(0.97f) + 3.0f));
    }
    /* ref: const VL=[0,0,0,0,0,0],WL=[0,0,0,0,0,0],PE=E.map(()=>[]);
     *      for(const o of notes){const K=KIND[o.n];VL[o.start]+=o.k*(o.p<.02?1:Math.exp(-o.p/.35));
     *      WL[o.start]=Math.max(WL[o.start],o.p<.02?1:Math.exp(-o.p/.3));for(const q of o.hist){const x=o.p-q.g,
     *      i=E.findIndex(e=>e.includes(q.a)&&e.includes(q.b));PE[i].push({x,amp:q.amp,K,rev:E[i][0]!==q.a});
     *      if(x>1)VL[q.b]+=q.amp*Math.exp(-(x-1)/.35)}} */
    npe = 0;
    for (i = 0; i < 12; i++) pe_n[i] = 0;
    for (i = 0; i < nnotes; i++) {
        const note_t *o = &notes[i];
        VL[o->start] += o->k * (o->p < 0.02f ? 1.0f : m_expf(-o->p / 0.35f));
        WL[o->start] = fmaxf_(WL[o->start], o->p < 0.02f ? 1.0f : m_expf(-o->p / 0.3f));
        for (j = 0; j < o->nhist; j++) {
            const hop_t *qq = &o->hist[j];
            float x = o->p - (float)qq->g;
            int e;
            for (e = 0; e < 12; e++)
                if ((E[e][0] == qq->a || E[e][1] == qq->a) && (E[e][0] == qq->b || E[e][1] == qq->b))
                    break;
            if (e < 12 && npe < PE_MAX) {
                pe[npe].x = x; pe[npe].amp = qq->amp; pe[npe].n = (int8_t)o->n; pe[npe].rev = (int8_t)(E[e][0] != qq->a);
                pe[npe].e = (int8_t)e;
                npe++;
                pe_n[e]++;
            }
            if (x > 1.0f)
                VL[qq->b] += qq->amp * m_expf(-(x - 1.0f) / 0.35f);
        }
    }
    {                                                /* PE[i]: las de cada arista, juntas y en el mismo orden */
        int start = 0;
        for (i = 0; i < 12; i++) { pe_at[i] = start; start += pe_n[i]; pe_n[i] = 0; }
        for (i = 0; i < npe; i++) {
            int e = pe[i].e;
            pe_idx[pe_at[e] + pe_n[e]++] = (int16_t)i;
        }
    }

    /* ref: const sh=z=>.68+.32*cl(.5+z/2),N=64;
     *      E.map((k,i)=>({k,i,z:P[k[0]][2]+P[k[1]][2]})).sort((a,b)=>a.z-b.z).forEach(({k,i})=>{ ... }); */
#define sh(z) (0.68f + 0.32f * cl(0.5f + (z) / 2.0f))
#define N 64
    for (i = 0; i < 12; i++) {                       /* orden estable de menor a mayor z (como Array.sort) */
        float z = P[E[i][0]][2] + P[E[i][1]][2];
        for (j = i; j > 0 && zsort[j - 1] > z; j--) {
            zsort[j] = zsort[j - 1];
            order[j] = order[j - 1];
        }
        zsort[j] = z;
        order[j] = i;
    }
    for (j = 0; j < 12; j++) {
        const int *k = E[order[j]];
        /* ref: const H5=k.includes(5)?H:1;if(U<.02||H5<.02)return;const a=P[k[0]],b=P[k[1]],dx=b[0]-a[0],dy=b[1]-a[1],
         *      L=Math.hypot(dx,dy);if(L<1.5)return;const nx=dy/L,ny=-dx/L,am=Math.min(1,L/55),ps=PE[i];let px=a[0],py=a[1]; */
        float H5 = (k[0] == 5 || k[1] == 5) ? H : 1.0f;
        const float *a, *b;
        float dx, dy, L, px, py, nx, ny, am;
        const int16_t *ps = &pe_idx[pe_at[order[j]]];
        int nps = pe_n[order[j]], s;
        if (U < 0.02f || H5 < 0.02f)
            continue;
        a = P[k[0]]; b = P[k[1]];
        dx = b[0] - a[0]; dy = b[1] - a[1];
        L = hypot_(dx, dy);
        if (L < 1.5f)
            continue;
        nx = dy / L; ny = -dx / L; am = fminf_(1.0f, L / 55.0f);
        px = a[0]; py = a[1];
        /* ref: for(let s=0;s<N;s+=2){let l=0;const pts=[];for(let j=s+1;j<=s+2;j++){const u=j/N;let d=0;l=0;
         *      for(const q of ps){...} l=Math.min(1,l);const o=d*am*Math.min(1,u/.07,(1-u)/.07);
         *      pts.push([a[0]+dx*u+nx*o,a[1]+dy*u+ny*o])}
         *      g.strokeStyle=tint((.95+.05*l)*sh(a[2]+(b[2]-a[2])*(s+1)/N)*U*(l>.05?1:H5),l*.75);g.lineWidth=2.6+l*1.2;
         *      g.beginPath();g.moveTo(px,py);pts.forEach(q=>g.lineTo(q[0],q[1]));g.stroke();[px,py]=pts[1]} */
        for (s = 0; s < N; s += 2) {
            float l = 0.0f, xy[6];
            int jj;
            xy[0] = px; xy[1] = py;
            for (jj = s + 1; jj <= s + 2; jj++) {
                float u = (float)jj / (float)N, d = 0.0f, o;
                int qi;
                l = 0.0f;
                /* ref: for(const q of ps){const x=q.x-(q.rev?1-u:u),W=q.K.w;if(Math.abs(x)<W*1.6)d+=q.amp*q.K.a*wave(x/W,X[1]);
                 *      l+=q.amp*(x>0?Math.exp(-x/tail):G(x,W*.25))} */
                for (qi = 0; qi < nps; qi++) {
                    const pe_t *qq = &pe[ps[qi]];
                    const kind_t *K = &KIND[qq->n];
                    float x = qq->x - (qq->rev ? 1.0f - u : u), W = K->w;
                    if ((x < 0.0f ? -x : x) < W * 1.6f)
                        d += qq->amp * K->a * wave(x / W, X[1]);
                    if (jj == s + 2)                 /* (el brillo del trozo es el de su final) */
                        l += qq->amp * (x > 0.0f ? m_expf(-x / tail) : G(x, W * 0.25f));
                }
                l = fminf_(1.0f, l);
                o = d * am * fminf_(1.0f, fminf_(u / 0.07f, (1.0f - u) / 0.07f));
                xy[2 * (jj - s)] = a[0] + dx * u + nx * o;
                xy[2 * (jj - s) + 1] = a[1] + dy * u + ny * o;
            }
            tint((0.95f + 0.05f * l) * sh(a[2] + (b[2] - a[2]) * (float)(s + 1) / (float)N) * U * (l > 0.05f ? 1.0f : H5),
                 l * 0.75f, col);
            dl_poly(xy, 3, 2.6f + l * 1.2f, col[0], col[1], col[2], 1.0f);
            px = xy[4]; py = xy[5];
        }
    }

    /* la cuerda (Materia < 25 %, y mientras se abre)
     * ref: if(U<.999){const A=P[0],B=P[2],dx=B[0]-A[0],dy=B[1]-A[1],L=Math.hypot(dx,dy)||1,nx=-dy/L,ny=dx/L,
     *      ts=(now/1000),st0=cl(X[0]/.25),tens=1+1.2*st0,M=48;let pts=[],en=0;
     *      for(let j=0;j<=M;j++){const u=j/M;let o=0;for(const z of strs){...}pts.push([A[0]+dx*u+nx*o,A[1]+dy*u+ny*o])}
     *      en=Math.min(1,en);g.globalAlpha=1-U;g.strokeStyle=tint(.62+.38*st0+.1*en,en*.6);g.lineWidth=3.8-1.2*st0+en*1.2;
     *      g.beginPath();pts.forEach(...);g.stroke(); for(const z of strs){...} g.globalAlpha=1} */
    if (U < 0.999f) {
        static float spts[2 * 49];
        const float *A = P[0], *B = P[2];
        float dx = B[0] - A[0], dy = B[1] - A[1], L = hypot_(dx, dy), nx, ny, st0 = cl(X[0] / 0.25f), en = 0.0f;
        const int M = 48;
        if (L == 0.0f) L = 1.0f;                     /* ref: ||1 */
        nx = -dy / L; ny = dx / L;
        float tens = 1.0f + 1.2f * st0;
        int zi;
        for (j = 0; j <= M; j++) {
            float u = (float)j / (float)M, o = 0.0f;
            /* ref: for(const z of strs){const age=Math.max(0,(now-z.t)/1000),env=z.k*Math.exp(-age/(.5+.9*X[2])),
             *      pl=u<z.at?u/z.at:(1-u)/(1-z.at),pin=sm(age/.05);o+=env*(11*(1-pin)*pl*Math.min(1,age/.02+.3)+
             *      pin*(12/Math.sqrt(z.n))*Math.sin(z.n*Math.PI*u)*Math.cos(T*(1.6+1.1*z.n)*tens*age+z.ph));if(j===0)en+=env} */
            for (zi = 0; zi < nstrs; zi++) {
                const str_t *z = &strs[zi];
                float age = fmaxf_(0.0f, (float)(int32_t)(now - z->t) / 1000.0f);
                float env = z->k * m_expf(-age / (0.5f + 0.9f * X[2]));
                float pl = u < z->at ? u / z->at : (1.0f - u) / (1.0f - z->at), pin = sm(age / 0.05f);
                o += env * (11.0f * (1.0f - pin) * pl * fminf_(1.0f, age / 0.02f + 0.3f) +
                            pin * (12.0f / m_sqrtf((float)z->n)) * m_sinf((float)z->n * PI * u) *
                            m_cosf(T * (1.6f + 1.1f * (float)z->n) * tens * age + z->ph));
                if (j == 0)
                    en += env;
            }
            spts[2 * j] = A[0] + dx * u + nx * o;
            spts[2 * j + 1] = A[1] + dy * u + ny * o;
        }
        en = fminf_(1.0f, en);
        tint(0.62f + 0.38f * st0 + 0.1f * en, en * 0.6f, col);
        dl_poly(spts, M + 1, 3.8f - 1.2f * st0 + en * 1.2f, col[0], col[1], col[2], 1.0f - U);
        /* ref: for(const z of strs){const age=Math.max(0,(now-z.t)/1000),w=z.k*Math.exp(-age/.3);if(w>.02){
         *      const q=pts[Math.round(z.at*M)];g.globalAlpha=(1-U)*w;g.fillStyle='#fff';g.beginPath();
         *      g.arc(q[0],q[1],2.5+1.5*w,0,T);g.fill()}} */
        for (zi = 0; zi < nstrs; zi++) {
            const str_t *z = &strs[zi];
            float age = fmaxf_(0.0f, (float)(int32_t)(now - z->t) / 1000.0f), w = z->k * m_expf(-age / 0.3f);
            if (w > 0.02f) {
                int qn = (int)mround(z->at * (float)M);
                dl_disc(spts[2 * qn], spts[2 * qn + 1], 2.5f + 1.5f * w, 255, 255, 255, (1.0f - U) * w);
            }
        }
    }

    /* los vértices
     * ref: P.forEach((p,i)=>{if(i!==0&&i!==2&&U<.05)return;if(i===5&&H<.05)return;const l=Math.min(1,VL[i]),rr=3.6+l*2.4;
     *      g.fillStyle='#000';g.beginPath();g.arc(p[0],p[1],rr+1.5,0,T);g.fill();g.fillStyle=tint((.95+.05*l)*sh(p[2]),l*.9);
     *      g.beginPath();g.arc(p[0],p[1],rr,0,T);g.fill();const w=WL[i];if(w>.02){...}}); */
    for (i = 0; i < 6; i++) {
        float l, rr;
        if (i != 0 && i != 2 && U < 0.05f)
            continue;
        if (i == 5 && H < 0.05f)
            continue;
        l = fminf_(1.0f, VL[i]);
        rr = 3.6f + l * 2.4f;
        dl_disc(P[i][0], P[i][1], rr + 1.5f, 0, 0, 0, 1.0f);
        tint((0.95f + 0.05f * l) * sh(P[i][2]), l * 0.9f, col);
        dl_disc(P[i][0], P[i][1], rr, col[0], col[1], col[2], 1.0f);
        /* ref: const w=WL[i];if(w>.02){g.globalAlpha=w;g.fillStyle='#fff';g.beginPath();g.arc(p[0],p[1],rr+.5*w,0,T);g.fill();
         *      g.globalAlpha=1} */
        if (WL[i] > 0.02f)
            dl_disc(P[i][0], P[i][1], rr + 0.5f * WL[i], 255, 255, 255, WL[i]);
    }
#undef sh
#undef N

    /* los cuatro relojes de mando
     * ref: X.forEach((q,i)=>{const x=36+i*56,y=213,an=u=>(-120+240*u)*Math.PI/180;g.strokeStyle=tint(.55,0);g.lineWidth=2.6;
     *      g.beginPath();g.arc(x,y,15,an(0)-Math.PI/2,an(1)-Math.PI/2);g.stroke();const h=an(q);g.strokeStyle='#fff';
     *      g.lineWidth=2.6;g.beginPath();g.moveTo(x+Math.sin(h)*4,y-Math.cos(h)*4);g.lineTo(x+Math.sin(h)*14,y-Math.cos(h)*14);g.stroke()}); */
    for (i = 0; i < 4; i++) {
        float x = 36.0f + (float)i * 56.0f, y = CLOCK_Y, hh = (-120.0f + 240.0f * needle[i]) * PI / 180.0f, xy[4];
        tint(0.55f, 0.0f, col);
        dl_dial(36 + i * 56, (int)CLOCK_Y, col[0], col[1], col[2]);
        xy[0] = x + m_sinf(hh) * 4.0f; xy[1] = y - m_cosf(hh) * 4.0f;
        xy[2] = x + m_sinf(hh) * 14.0f; xy[3] = y - m_cosf(hh) * 14.0f;
        if (g_page == PAGE_FX && !FX_READY(i))
            continue;                                /* FX: una rueda sin efecto, sin aguja */
        dl_poly(xy, 2, 2.6f, 255, 255, 255, 1.0f);
        if (page_x > 0.0f) {                         /* con LFO, FX o DRM, la punta en el color del theme: lo que se cambia no es
                                                      * la rueda del sonido (Alberto, 28/12/2026) */
            xy[0] = x + m_sinf(hh) * TIP_R; xy[1] = y - m_cosf(hh) * TIP_R;
            xy[2] = x + m_sinf(hh) * 14.0f; xy[3] = y - m_cosf(hh) * 14.0f;
            dl_poly(xy, 2, 2.6f, THEME_R, THEME_G, THEME_B, page_x);
        }
        if (arc_hi[i] - arc_lo[i] > ARC_MIN) {
            int lfo = arc_lfo[i];                    /* el del LFO, en blanco (Alberto, 28/12/2026) */
            dl_arc(x, y, ARC_R, (-120.0f + 240.0f * arc_lo[i]) * PI / 180.0f - PI / 2.0f,
                   (-120.0f + 240.0f * arc_hi[i]) * PI / 180.0f - PI / 2.0f, ARC_W, lfo ? 255 : THEME_R, lfo ? 255 : THEME_G,
                   lfo ? 255 : THEME_B);
        }
    }

    /* tempo (blanco) y swing (rosa), 3 cifras cada uno
     * ref: const pad=n=>String(n).padStart(3,'0'),tp=pad(...gr-tp...),sw=pad(...gr-sw...); g.font='bold 15px ...';
     *      g.fillStyle='#fff';g.fillText(tp,10,9);g.fillStyle='rgb('+C.join(',')+')';g.fillText(sw,10+w,9) */
    if (g_page == PAGE_LFO)
        lfo_draw();
    else {
        int tp = g_bpm, sw = g_swing;
        dl_glyph(0, tp / 100 % 10, 255, 255, 255);
        dl_glyph(1, tp / 10 % 10, 255, 255, 255);
        dl_glyph(2, tp % 10, 255, 255, 255);
        dl_glyph(3, sw / 100 % 10, THEME_R, THEME_G, THEME_B);
        dl_glyph(4, sw / 10 % 10, THEME_R, THEME_G, THEME_B);
        dl_glyph(5, sw % 10, THEME_R, THEME_G, THEME_B);
    }

    strip_draw(now);                                 /* la tira de abajo (strip.c, DISENO.md 4.8; no es de la referencia) */

    if (g_debug && !g_saved_until) {                                   /* el modo de depuración (no es de la referencia) */
        char t[32];
        static const char *const NAME[4] = {"CPU ", " MAX ", " LCD ", " FPS "};   /* audio: media y peor bloque; pantalla */
        int num[4], n = 0, part;
        num[0] = g_cpu_avg < 0 ? -1 : (g_cpu_avg + 5) / 10;
        num[1] = g_cpu_max < 0 ? -1 : (g_cpu_max + 9) / 10;   /* (el peor, hacia arriba) */
        num[2] = g_lcd;
        num[3] = g_fps;
        for (part = 0; part < 4; part++) {
            const char *s = NAME[part];
            int val = num[part] > 999 ? 999 : num[part];
            if (part >= 2 && val < 0)
                break;                               /* (los ports que no miden la pantalla) */
            for (; *s; s++) t[n++] = *s;
            if (val < 0) { t[n++] = '-'; continue; }
            if (val >= 100) t[n++] = (char)('0' + val / 100);
            if (val >= 10) t[n++] = (char)('0' + val / 10 % 10);
            t[n++] = (char)('0' + val % 10);
        }
        t[n] = 0;
        dl_text57(MOINE_W - 8 - 6 * n, 12, t, g_cpu_max >= 700 ? 242 : 240, g_cpu_max >= 700 ? 150 : 238,
                  g_cpu_max >= 700 ? 60 : 232);
    }
}

/* ---- draw(now) ------------------------------------------------------------------------------------- */
static int rows_prev0 = MOINE_H, rows_prev1 = -1, rows_y0 = MOINE_H, rows_y1 = -1;

static void raw_update(void)                         /* S[i].value: las ruedas de verdad (o la de una prueba) */
{
    int i;
    for (i = 0; i < 4; i++) {
        float v = knob_now(i);                       /* los relojes se mueven con su vaivén */
        if (v != raw_seen[i])
            raw_seen[i] = raw[i] = v;
    }
}

void scene_knob_exact(int k, float pct)
{
    if (k < 0 || k > 3)
        return;
    g_knob[k] = (int)(pct + 0.5f);
    raw_seen[k] = (float)g_knob[k];
    raw[k] = pct;
}

static int other_knobs(void) { return g_page != PAGE_SOUND || DRUM_KNOBS; }   /* las ruedas no mueven el sonido del sinte */

static float dial(int i)                             /* lo que enseña el reloj i, 0..1 */
{
    return g_page == PAGE_FX ? (float)g_fx[i] / 100.0f : g_mode == MODE_DRM ? knob_now(NKNOBS + i) / 100.0f : raw[i] / 100.0f;
}

static void arcs_move(void)                          /* cada fotograma, hacia el recorrido; sin él, hacia la aguja */
{
    int i, lo, hi;
    for (i = 0; i < 4; i++) {
        int on = g_page != PAGE_FX && moine_knob_range(KNOB_BASE + i, &lo, &hi);   /* (en DRM, los de la batería) */
        float x = g_mode == MODE_DRM ? knob_now(NKNOBS + i) / 100.0f : X[i];
        if (on)
            arc_lfo[i] = g_lfo_amt[KNOB_BASE + i] > 0;
        if (arc_hi[i] - arc_lo[i] <= ARC_MIN)
            arc_lo[i] = arc_hi[i] = x;               /* cerrado: con la aguja, para abrirse desde ella */
        arc_lo[i] += ((on ? (float)lo / 100.0f : x) - arc_lo[i]) * 0.2f;
        arc_hi[i] += ((on ? (float)hi / 100.0f : x) - arc_hi[i]) * 0.2f;
    }
}

/* ref: const X=S.map(e=>e.value/100) ... c1=X[0],cam=X[0] ... let uT=X[0]>=.25?1:0 ... let hT=X[0]>=.5?1:0; */
void scene_init(uint32_t now_ms)
{
    int i;
    raw_update();
    for (i = 0; i < 4; i++)
        X[i] = needle[i] = arc_lo[i] = arc_hi[i] = raw[i] / 100.0f;   /* (al encender y al cargar: JAM, el sonido) */
    page_x = 0.0f;
    tm = 1.0f;
    for (i = 0; i < 9; i++)
        tm_ph[i] = TMW[i] * tm;
    spin = 0.5f;
    c1 = cam = X[0];
    uT = X[0] >= 0.25f ? 1.0f : 0.0f;
    hT = X[0] >= 0.5f ? 1.0f : 0.0f;
    last = now_ms;
    nnotes = nstrs = 0;
    prev = -1;
    rnd_state = 0x4D6F696Eu;                         /* la misma semilla siempre: capturas repetibles */
    for (i = 0; i < 6; i++) {                        /* NB: los vecinos de cada vértice, en el orden de E */
        int e;
        NBn[i] = 0;
        for (e = 0; e < 12; e++)
            if (E[e][0] == i || E[e][1] == i)
                NB[i][NBn[i]++] = E[e][0] == i ? E[e][1] : E[e][0];
    }
}

void scene_seed(uint32_t seed) { rnd_state = seed ? seed : 0x4D6F696Eu; }

void scene_play(int note, int velocity, uint32_t now_ms)
{
    int n = note < SCENE_REG_MID ? 1 : note < SCENE_REG_HIGH ? 2 : 3;
    play(n, (float)velocity / 127.0f, now_ms);
}

static void rows_after_render(void)
{
    rows_prev0 = rows_y0;
    rows_prev1 = rows_y1;
    dl_rows(&rows_y0, &rows_y1);
}

int scene_rows(int *y0, int *y1)
{
    *y0 = rows_y0 < rows_prev0 ? rows_y0 : rows_prev0;
    *y1 = rows_y1 > rows_prev1 ? rows_y1 : rows_prev1;
    return *y1 >= *y0;
}

void scene_render_now(uint32_t now_ms)
{
    raw_update();
    render(now_ms);
    rows_prev0 = 0;                                  /* todo: venimos de otra pantalla */
    rows_prev1 = MOINE_H - 1;
    dl_rows(&rows_y0, &rows_y1);
}

/* ref: function draw(now){requestAnimationFrame(draw);if(now-last<40)return;const dt=Math.min(.08,(now-last)/1000);last=now;
 *      if(!still){tm+=dt;spin+=dt*(.2+.16*Math.sin(Math.PI*Math.min(1,MAP(cam)*.75)))*UNF();strs=strs.filter(...);...}
 *      S.forEach((e,i)=>X[i]+=(e.value/100-X[i])*.2);hT=S[0].value>=50?Math.min(1,hT+dt/.5):Math.max(0,hT-dt/.5);
 *      uT=S[0].value>=25?Math.min(1,uT+dt/.45):Math.max(0,uT-dt/.45);const k=1-Math.exp(-dt*5);
 *      c1+=(S[0].value/100-c1)*k;cam+=(c1-cam)*k;render(now)} */
int scene_draw(uint32_t now, int visible)
{
    float dt, k;
    int i;
    if ((int32_t)(now - last) < 40)
        return 0;
    dt = fminf_(0.08f, (float)(now - last) / 1000.0f);
    last = now;
    tm += dt;
    for (i = 0; i < 9; i++) {
        tm_ph[i] += dt * TMW[i];
        if (tm_ph[i] >= T)
            tm_ph[i] -= T;
    }
    spin += dt * (0.2f + 0.16f * m_sinf(PI * fminf_(1.0f, MAP(cam) * 0.75f))) * UNF();
    if (spin >= T)
        spin -= T;                                   /* (da igual para los senos; ver arriba) */
    {                                                /* ref: strs=strs.filter(z=>now-z.t<6000) */
        int keep = 0;
        for (i = 0; i < nstrs; i++)
            if ((int32_t)(now - strs[i].t) < 6000)
                strs[keep++] = strs[i];
        nstrs = keep;
    }
    raw_update();
    for (i = 0; i < 4; i++) {
        X[i] += (raw[i] / 100.0f - X[i]) * 0.2f;
        needle[i] += (dial(i) - needle[i]) * (g_lfo_amt[KNOB_BASE + i] && g_page != PAGE_FX ? 1.0f : 0.2f);
    }
    arcs_move();
    page_x += ((other_knobs() ? 1.0f : 0.0f) - page_x) * 0.35f;
    if (page_x < 0.004f && !other_knobs())
        page_x = 0.0f;
    hT = raw[0] >= 50.0f ? fminf_(1.0f, hT + dt / 0.5f) : fmaxf_(0.0f, hT - dt / 0.5f);
    uT = raw[0] >= 25.0f ? fminf_(1.0f, uT + dt / 0.45f) : fmaxf_(0.0f, uT - dt / 0.45f);
    k = 1.0f - m_expf(-dt * 5.0f);
    c1 += (raw[0] / 100.0f - c1) * k;
    cam += (c1 - cam) * k;
    if (!visible)
        return 0;
    render(now);
    rows_after_render();
    return 1;
}
