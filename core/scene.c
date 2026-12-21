/* Moine: la pantalla de Instrumento. Portada 1:1 del <script> de docs/referencia/pantalla-v16.html (la
 * referencia que manda): mismos nombres, mismas constantes y mismo orden, para poder comparar línea a línea.
 * Las líneas de la referencia van en los comentarios "ref:".
 *
 * ORDEN 1: la figura y la cámara, sin notas (notes y strs vacíos: advance, branch y play llegan con las notas).
 * Cambios obligados, sin efecto en lo que se ve:
 *   - Math.random -> m_rand() con semilla (para repetir capturas). Aún no se usa (solo lo usan las notas).
 *   - tm y spin crecen sin parar; en float perderían precisión al cabo de horas. tm se guarda como una fase
 *     por cada frecuencia que la usa (tmw(), siempre entre 0 y 2π) y spin da la vuelta cada 2π: los senos y
 *     cosenos salen iguales que en la referencia.
 * Fuera (solo de la maqueta): beat (notas de demostración), los botones, tour y prefers-reduced-motion. */
#include "internal.h"

#define PI M_PI_F
#define T (2.0f * PI)
static const float CX = 120.0f, CY = 94.0f;
static const float C[3] = {255, 140, 226}, HI[3] = {255, 226, 247};
static const int E[12][2] = {{4, 0}, {4, 1}, {4, 2}, {4, 3}, {0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 5}, {1, 5}, {2, 5}, {3, 5}};

/* ref: let strs=[],notes=[],last=0,tm=1,spin=.5,beat=1.5,prev=-1,c1=X[0],cam=X[0],tour=0; */
static float X[4];                                   /* las ruedas suavizadas, 0..1 */
static float raw[4];                                 /* las ruedas tal cual (S[i].value), 0..100 */
static int raw_seen[4];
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
        float v = fminf_(255.0f, C[i] * k + (HI[i] - C[i] * k) * l);
        int r = (int)mround(v);
        rgb[i] = r < 0 ? 0 : r > 255 ? 255 : r;
    }
}

/* ---- render(now) ---------------------------------------------------------------------------------- */
static float advance(uint32_t now)                   /* ref: function advance(now){... return tail} (sin notas) */
{
    float tail = 0.22f + 0.4f * X[2];
    (void)now;
    return tail;
}

static void render(uint32_t now)
{
    float P[6][3], v[6][3], U, m, r, H, h, q, el, tl, ro, az, D, R;
    float ct, st, ca, sa, cv, sv, cr, sr;
    float VL[6] = {0}, WL[6] = {0};
    float zsort[12];
    int order[12], i, j, col[3];
    float tail = advance(now);
    (void)tail;                                      /* (lo usarán las notas) */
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
    /* ref: const VL=[0,0,0,0,0,0],WL=[0,0,0,0,0,0],PE=E.map(()=>[]); for(const o of notes){...}  (sin notas aún) */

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
        float dx, dy, L, px, py;
        int s;
        if (U < 0.02f || H5 < 0.02f)
            continue;
        a = P[k[0]]; b = P[k[1]];
        dx = b[0] - a[0]; dy = b[1] - a[1];
        L = hypot_(dx, dy);
        if (L < 1.5f)
            continue;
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
                l = 0.0f;                            /* (las notas suman aquí: d y l) */
                l = fminf_(1.0f, l);
                o = d;                               /* o = d*am*min(1,u/.07,(1-u)/.07): d = 0 sin notas */
                xy[2 * (jj - s)] = a[0] + dx * u + (dy / L) * o;
                xy[2 * (jj - s) + 1] = a[1] + dy * u + (-dx / L) * o;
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
        for (j = 0; j <= M; j++) {
            float u = (float)j / (float)M, o = 0.0f;  /* (las notas de la cuerda suman aquí: o y en) */
            spts[2 * j] = A[0] + dx * u + nx * o;
            spts[2 * j + 1] = A[1] + dy * u + ny * o;
        }
        en = fminf_(1.0f, en);
        tint(0.62f + 0.38f * st0 + 0.1f * en, en * 0.6f, col);
        dl_poly(spts, M + 1, 3.8f - 1.2f * st0 + en * 1.2f, col[0], col[1], col[2], 1.0f - U);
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
        dl_disc(P[i][0], P[i][1], rr + 1.5f, 0, 0, 0);
        tint((0.95f + 0.05f * l) * sh(P[i][2]), l * 0.9f, col);
        dl_disc(P[i][0], P[i][1], rr, col[0], col[1], col[2]);
        (void)WL;                                    /* (el destello blanco del contacto: con las notas) */
    }
#undef sh
#undef N

    /* los cuatro relojes de mando
     * ref: X.forEach((q,i)=>{const x=36+i*56,y=213,an=u=>(-120+240*u)*Math.PI/180;g.strokeStyle=tint(.55,0);g.lineWidth=2.6;
     *      g.beginPath();g.arc(x,y,15,an(0)-Math.PI/2,an(1)-Math.PI/2);g.stroke();const h=an(q);g.strokeStyle='#fff';
     *      g.lineWidth=2.6;g.beginPath();g.moveTo(x+Math.sin(h)*4,y-Math.cos(h)*4);g.lineTo(x+Math.sin(h)*14,y-Math.cos(h)*14);g.stroke()}); */
    for (i = 0; i < 4; i++) {
        float x = 36.0f + (float)i * 56.0f, y = 213.0f, hh = (-120.0f + 240.0f * X[i]) * PI / 180.0f, xy[4];
        tint(0.55f, 0.0f, col);
        dl_arc(x, y, 15.0f, -120.0f * PI / 180.0f - PI / 2.0f, 120.0f * PI / 180.0f - PI / 2.0f, 2.6f, col[0], col[1], col[2]);
        xy[0] = x + m_sinf(hh) * 4.0f; xy[1] = y - m_cosf(hh) * 4.0f;
        xy[2] = x + m_sinf(hh) * 14.0f; xy[3] = y - m_cosf(hh) * 14.0f;
        dl_poly(xy, 2, 2.6f, 255, 255, 255, 1.0f);
    }

    /* tempo (blanco) y swing (rosa), 3 cifras cada uno
     * ref: const pad=n=>String(n).padStart(3,'0'),tp=pad(...gr-tp...),sw=pad(...gr-sw...); g.font='bold 15px ...';
     *      g.fillStyle='#fff';g.fillText(tp,10,9);g.fillStyle='rgb('+C.join(',')+')';g.fillText(sw,10+w,9) */
    {
        int tp = g_bpm, sw = g_swing;
        dl_glyph(0, tp / 100 % 10, 255, 255, 255);
        dl_glyph(1, tp / 10 % 10, 255, 255, 255);
        dl_glyph(2, tp % 10, 255, 255, 255);
        dl_glyph(3, sw / 100 % 10, (int)C[0], (int)C[1], (int)C[2]);
        dl_glyph(4, sw / 10 % 10, (int)C[0], (int)C[1], (int)C[2]);
        dl_glyph(5, sw % 10, (int)C[0], (int)C[1], (int)C[2]);
    }

    if (g_debug) {                                   /* el modo de depuración (no es de la referencia) */
        char t[32];
        int n = 0, v2, part;
        const char *s = "CPU ";
        for (; *s; s++) t[n++] = *s;
        for (part = 0; part < 2; part++) {
            v2 = part ? g_cpu_max : g_cpu_avg;
            if (part) { s = " MAX "; for (; *s; s++) t[n++] = *s; }
            if (v2 < 0) { t[n++] = '-'; t[n++] = '-'; continue; }
            if (v2 >= 1000) t[n++] = (char)('0' + v2 / 1000 % 10);
            if (v2 >= 100) t[n++] = (char)('0' + v2 / 100 % 10);
            t[n++] = (char)('0' + v2 / 10 % 10);
            t[n++] = '.';
            t[n++] = (char)('0' + v2 % 10);
            t[n++] = '%';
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
    for (i = 0; i < 4; i++)
        if (g_knob[i] != raw_seen[i]) {
            raw_seen[i] = g_knob[i];
            raw[i] = (float)g_knob[i];
        }
}

void scene_knob_exact(int k, float pct)
{
    if (k < 0 || k > 3)
        return;
    g_knob[k] = (int)(pct + 0.5f);
    raw_seen[k] = g_knob[k];
    raw[k] = pct;
}

/* ref: const X=S.map(e=>e.value/100) ... c1=X[0],cam=X[0] ... let uT=X[0]>=.25?1:0 ... let hT=X[0]>=.5?1:0; */
void scene_init(uint32_t now_ms)
{
    int i;
    raw_update();
    for (i = 0; i < 4; i++)
        X[i] = raw[i] / 100.0f;
    tm = 1.0f;
    for (i = 0; i < 9; i++)
        tm_ph[i] = TMW[i] * tm;
    spin = 0.5f;
    c1 = cam = X[0];
    uT = X[0] >= 0.25f ? 1.0f : 0.0f;
    hT = X[0] >= 0.5f ? 1.0f : 0.0f;
    last = now_ms;
    rnd_state = 0x4D6F696Eu;
    (void)m_rand;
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
    raw_update();
    for (i = 0; i < 4; i++)
        X[i] += (raw[i] / 100.0f - X[i]) * 0.2f;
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
