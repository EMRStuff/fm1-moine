/* Moine: el dibujante de la pantalla de Instrumento. Hace lo que hace el <canvas> de la referencia
 * (docs/referencia/pantalla-v16.html) con lo que esta usa: líneas gruesas con extremos y uniones redondos
 * (lineCap/lineJoin 'round'), círculos rellenos, arcos, las cifras de Chrome y transparencia (globalAlpha),
 * siempre CON SUAVIZADO y en el mismo orden de pintado que el canvas.
 *
 * No hay imagen completa en memoria: cada fotograma se apunta como una lista de trazos (dl_*), y la lista se
 * dibuja por franjas de RASTER_ROWS filas cuando el port las pide (raster_band). Todo cabe en la memoria de la
 * imagen del Grid (57,6 KB, que en Instrumento no se usa), en vez de una imagen de 115 KB en RGB565.
 *
 * El suavizado: la cobertura de cada píxel (su centro en x + 0,5, y + 0,5) es clamp(medio ancho + 0,5 -
 * distancia al trazo), que es el área cubierta en un borde recto. Un trazo de varios tramos cubre cada píxel
 * una sola vez (como un camino del canvas: la cobertura del trazo entero es el máximo de la de sus tramos). */
#include "internal.h"
#include "scene_font.h"

enum { PR_POLY, PR_DISC, PR_ARC, PR_GLYPH, PR_TEXT57 };
typedef struct {
    uint8_t type, r, g, b;
    uint8_t alpha;                                   /* globalAlpha, 0..255 */
    uint8_t slot, digit, pad;
    int16_t x0, y0, x1, y1;                          /* la caja que puede tocar (incluida) */
    float w;                                         /* ancho de línea, o radio del círculo */
    uint16_t p0, np;                                 /* los puntos del trazo en pts[] */
    float cx, cy, rad, a0, a1;                       /* círculo y arco */
} prim_t;

#define MAXPRIM 480
#define MAXPTS 1280                                  /* (x, y) */
typedef struct {                                     /* todo vive en g_screen (la imagen del Grid, que en */
    prim_t prims[MAXPRIM];                           /* Instrumento no se usa): ver internal.h */
    float pts[2 * MAXPTS];
    uint8_t cov[MOINE_W * RASTER_ROWS];              /* la cobertura de un trazo, mientras se dibuja */
    uint8_t tmp[MOINE_W * RASTER_ROWS * 3];          /* la franja de moine_band */
} scene_mem_t;
typedef char scene_mem_fits[sizeof(scene_mem_t) <= sizeof(screen_mem_t) ? 1 : -1];
#define SM ((scene_mem_t *)(void *)&g_screen)
#define prims (SM->prims)
#define pts (SM->pts)
#define cov (SM->cov)
static int nprim, npts;

uint8_t *raster_tmp(void) { return SM->tmp; }
static char text57[32];                              /* el texto del modo de depuración (uno solo) */
static int dl_ry0, dl_ry1;

void dl_begin(void)
{
    nprim = npts = 0;
    dl_ry0 = MOINE_H;
    dl_ry1 = -1;
}

void dl_rows(int *y0, int *y1) { *y0 = dl_ry0; *y1 = dl_ry1; }

static int ifloor(float x) { return (int)m_floorf(x); }

static prim_t *add(int type, float x0, float y0, float x1, float y1, int r, int g, int b, float alpha)
{
    prim_t *p;
    if (nprim >= MAXPRIM)
        return 0;
    p = &prims[nprim++];
    p->type = (uint8_t)type;
    p->r = (uint8_t)r; p->g = (uint8_t)g; p->b = (uint8_t)b;
    alpha = m_clampf(alpha, 0.0f, 1.0f);
    p->alpha = (uint8_t)(alpha * 255.0f + 0.5f);
    p->x0 = (int16_t)(x0 < 0.0f ? 0 : x0 > 239.0f ? 240 : ifloor(x0));
    p->y0 = (int16_t)(y0 < 0.0f ? 0 : y0 > 239.0f ? 240 : ifloor(y0));
    p->x1 = (int16_t)(x1 < 0.0f ? -1 : x1 > 239.0f ? 239 : ifloor(x1));
    p->y1 = (int16_t)(y1 < 0.0f ? -1 : y1 > 239.0f ? 239 : ifloor(y1));
    if (p->x1 < p->x0 || p->y1 < p->y0 || !p->alpha) {   /* fuera de la pantalla o invisible */
        nprim--;
        return 0;
    }
    if (p->y0 < dl_ry0) dl_ry0 = p->y0;
    if (p->y1 > dl_ry1) dl_ry1 = p->y1;
    return p;
}

void dl_poly(const float *xy, int n, float width, int r, int g, int b, float alpha)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, e = width * 0.5f + 1.0f;
    prim_t *p;
    int i;
    if (n < 2 || npts + n > MAXPTS)
        return;
    for (i = 0; i < n; i++) {
        float x = xy[2 * i], y = xy[2 * i + 1];
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    p = add(PR_POLY, x0 - e, y0 - e, x1 + e, y1 + e, r, g, b, alpha);
    if (!p)
        return;
    p->w = width;
    p->p0 = (uint16_t)npts;
    p->np = (uint16_t)n;
    for (i = 0; i < 2 * n; i++)
        pts[2 * npts + i] = xy[i];
    npts += n;
}

void dl_disc(float cx, float cy, float rad, int r, int g, int b, float alpha)
{
    prim_t *p = add(PR_DISC, cx - rad - 1.0f, cy - rad - 1.0f, cx + rad + 1.0f, cy + rad + 1.0f, r, g, b, alpha);
    if (p) { p->cx = cx; p->cy = cy; p->rad = rad; }
}

void dl_arc(float cx, float cy, float rad, float a0, float a1, float width, int r, int g, int b)
{
    float e = rad + width * 0.5f + 1.0f;
    prim_t *p = add(PR_ARC, cx - e, cy - e, cx + e, cy + e, r, g, b, 1.0f);
    if (p) { p->cx = cx; p->cy = cy; p->rad = rad; p->a0 = a0; p->a1 = a1; p->w = width; }
}

void dl_glyph(int slot, int digit, int r, int g, int b)
{
    const scene_font_slot_t *s = &SCENE_FONT[slot];
    prim_t *p = add(PR_GLYPH, (float)s->x, (float)s->y, (float)(s->x + s->w - 1), (float)(s->y + s->h - 1), r, g, b, 1.0f);
    if (p) { p->slot = (uint8_t)slot; p->digit = (uint8_t)digit; }
}

void dl_text57(int x, int y, const char *s, int r, int g, int b)
{
    int n = 0;
    prim_t *p;
    while (s[n] && n < (int)sizeof text57 - 1) { text57[n] = s[n]; n++; }
    text57[n] = 0;
    p = add(PR_TEXT57, (float)x, (float)y, (float)(x + 6 * n), (float)(y + 6), r, g, b, 1.0f);
    if (p) { p->cx = (float)x; p->cy = (float)y; }
}

/* ---- dibujar una franja --------------------------------------------------------------------------- */
/* mezclar el color del trazo sobre el píxel: px += (color - px) · a, con a = cobertura · globalAlpha,
 * redondeando (multiplicaciones en coma flotante: el FM-1 las hace en hardware; las divisiones, no tan rápido) */
static void blend(uint8_t *px, const prim_t *p, uint32_t c)   /* c: cobertura 0..255 */
{
    float a = (float)(c * p->alpha) * (1.0f / 65025.0f);
    px[0] = (uint8_t)((float)px[0] + ((float)p->r - (float)px[0]) * a + 0.5f);
    px[1] = (uint8_t)((float)px[1] + ((float)p->g - (float)px[1]) * a + 0.5f);
    px[2] = (uint8_t)((float)px[2] + ((float)p->b - (float)px[2]) * a + 0.5f);
}

static float fast_sqrt(float x)                      /* raíz sin divisiones (error relativo < 1e-6) */
{
    union { float f; uint32_t u; } v;
    float y;
    v.f = x;
    v.u = 0x5F3759DFu - (v.u >> 1);                  /* 1/raíz aproximada, y tres vueltas de Newton */
    y = v.f;
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    return x * y;
}

/* la cobertura de un píxel a distancia² d2 de la línea central de un trazo de medio ancho hw */
static uint32_t coverage(float d2, float hw)
{
    float in = hw - 0.5f, out = hw + 0.5f, c;
    if (d2 >= out * out)
        return 0;
    if (in > 0.0f && d2 <= in * in)
        return 255;
    c = out - fast_sqrt(d2);
    return c >= 1.0f ? 255u : (uint32_t)(c * 255.0f + 0.5f);
}

/* En cada fila, qué píxeles puede tocar un tramo: el tramo engordado R (una "cápsula": un rectángulo con un
 * círculo en cada punta) cortado por la fila. Es convexo, así que es un intervalo [lo, hi]. Devuelve 0 si la
 * fila no lo toca. Así solo se calculan los píxeles cerca de la línea, no toda su caja. */
static int capsule_span(float ax, float ay, float bx, float by, float R, float yc, float *lo, float *hi)
{
    float l = 1e30f, h = -1e30f, d, s, vx = bx - ax, vy = by - ay, L2 = vx * vx + vy * vy;
    d = yc - ay;
    if (d * d < R * R) { s = fast_sqrt(R * R - d * d); if (ax - s < l) l = ax - s; if (ax + s > h) h = ax + s; }
    d = yc - by;
    if (d * d < R * R) { s = fast_sqrt(R * R - d * d); if (bx - s < l) l = bx - s; if (bx + s > h) h = bx + s; }
    if (L2 > 0.0f) {                                 /* el rectángulo: A ± R·n, B ± R·n */
        float k = R * (1.0f / fast_sqrt(L2)), nx = -vy * k, ny = vx * k;
        float cxs[4] = {ax - nx, bx - nx, bx + nx, ax + nx}, cys[4] = {ay - ny, by - ny, by + ny, ay + ny};
        int i;
        for (i = 0; i < 4; i++) {
            float x1 = cxs[i], y1 = cys[i], x2 = cxs[(i + 1) & 3], y2 = cys[(i + 1) & 3];
            if ((yc >= y1 && yc <= y2) || (yc >= y2 && yc <= y1)) {
                float x = y2 != y1 ? x1 + (x2 - x1) * (yc - y1) / (y2 - y1) : (x1 < x2 ? x1 : x2);
                float xx = y2 != y1 ? x : (x1 > x2 ? x1 : x2);
                if (x < l) l = x;
                if (xx > h) h = xx;
                if (x > h) h = x;
            }
        }
    }
    *lo = l;
    *hi = h;
    return h >= l;
}

static void span_px(float lo, float hi, const prim_t *p, int *xa, int *xb)   /* centros x + 0,5 en [lo, hi] */
{
    int a = ifloor(lo - 0.5f) + 1, b = ifloor(hi - 0.5f);
    if (a < p->x0) a = p->x0;
    if (b > p->x1) b = p->x1;
    *xa = a;
    *xb = b;
}

static float seg_d2(const float *s, float px, float py)    /* distancia² del punto al tramo s[0..3] */
{
    float vx = s[2] - s[0], vy = s[3] - s[1], wx = px - s[0], wy = py - s[1], l2 = vx * vx + vy * vy, t = 0.0f;
    if (l2 > 0.0f) {
        t = (wx * vx + wy * vy) / l2;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    }
    wx -= t * vx;
    wy -= t * vy;
    return wx * wx + wy * wy;
}

static void band_poly(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    const float *q = &pts[2 * p->p0];
    float hw = p->w * 0.5f, R = hw + 0.5f;
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1;
    int x, y, k;
    if (p->np <= 3) {                                /* trazo corto (los de las aristas): una sola pasada */
        for (y = ya; y <= yb; y++) {
            float yc = (float)y + 0.5f, lo = 1e30f, hi = -1e30f, l, h;
            int xa, xb;
            uint8_t *row = &rgb[(y - y0) * MOINE_W * 3];
            for (k = 0; k + 1 < p->np; k++)
                if (capsule_span(q[2 * k], q[2 * k + 1], q[2 * k + 2], q[2 * k + 3], R, yc, &l, &h)) {
                    if (l < lo) lo = l;
                    if (h > hi) hi = h;
                }
            if (hi < lo)
                continue;
            span_px(lo, hi, p, &xa, &xb);
            for (x = xa; x <= xb; x++) {
                float xc = (float)x + 0.5f, d2 = seg_d2(q, xc, yc);
                uint32_t v;
                if (p->np == 3) {
                    float d2b = seg_d2(q + 2, xc, yc);
                    if (d2b < d2) d2 = d2b;
                }
                v = coverage(d2, hw);
                if (v)
                    blend(&row[x * 3], p, v);
            }
        }
        return;
    }
    {                                                /* trazo largo (la cuerda): cobertura máxima de sus tramos */
        int16_t rl[RASTER_ROWS], rr[RASTER_ROWS];    /* lo que se tocó en cada fila */
        for (y = ya; y <= yb; y++) {
            rl[y - y0] = MOINE_W;
            rr[y - y0] = -1;
        }
        for (k = 0; k + 1 < p->np; k++) {
            const float *s = &q[2 * k];
            float sy0 = (s[1] < s[3] ? s[1] : s[3]) - R, sy1 = (s[1] > s[3] ? s[1] : s[3]) + R;
            int ys = ifloor(sy0), ye = ifloor(sy1);
            if (ys < ya) ys = ya;
            if (ye > yb) ye = yb;
            for (y = ys; y <= ye; y++) {
                float yc = (float)y + 0.5f, lo, hi;
                int xa, xb;
                uint8_t *c = &cov[(y - y0) * MOINE_W];
                if (!capsule_span(s[0], s[1], s[2], s[3], R, yc, &lo, &hi))
                    continue;
                span_px(lo, hi, p, &xa, &xb);
                if (xa > xb)
                    continue;
                {                            /* la parte de la fila en uso [rl, rr] crece, y lo nuevo empieza en 0 */
                    int l = rl[y - y0], r = rr[y - y0], nl, nr;
                    if (r < l) { l = xa; r = xa - 1; }
                    nl = xa < l ? xa : l;
                    nr = xb > r ? xb : r;
                    for (x = nl; x < l; x++) c[x] = 0;
                    for (x = r + 1; x <= nr; x++) c[x] = 0;
                    rl[y - y0] = (int16_t)nl;
                    rr[y - y0] = (int16_t)nr;
                }
                for (x = xa; x <= xb; x++) {
                    uint32_t v = coverage(seg_d2(s, (float)x + 0.5f, yc), hw);
                    if (v > c[x])
                        c[x] = (uint8_t)v;
                }
            }
        }
        for (y = ya; y <= yb; y++) {
            const uint8_t *c = &cov[(y - y0) * MOINE_W];
            uint8_t *row = &rgb[(y - y0) * MOINE_W * 3];
            for (x = rl[y - y0]; x <= rr[y - y0]; x++)
                if (c[x])
                    blend(&row[x * 3], p, c[x]);
        }
    }
}

static void band_disc(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    for (y = ya; y <= yb; y++) {
        float dy = (float)y + 0.5f - p->cy;
        for (x = p->x0; x <= p->x1; x++) {
            float dx = (float)x + 0.5f - p->cx, d2 = dx * dx + dy * dy, out = p->rad + 0.5f, in = p->rad - 0.5f, c;
            if (d2 >= out * out)
                continue;
            c = d2 <= in * in ? 1.0f : out - fast_sqrt(d2);
            blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, (uint32_t)(c * 255.0f + 0.5f));
        }
    }
}

/* el arco del canvas: de a0 a a1 en el sentido de las agujas del reloj (y hacia abajo); el hueco que queda
 * (a1 .. a0 + 2π) tiene que ser de menos de media vuelta (los relojes de mando: hueco de 120°) */
static void band_arc(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    float hw = p->w * 0.5f;
    float e0x = m_cosf(p->a0), e0y = m_sinf(p->a0), e1x = m_cosf(p->a1), e1y = m_sinf(p->a1);
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    for (y = ya; y <= yb; y++) {
        float dy = (float)y + 0.5f - p->cy;
        for (x = p->x0; x <= p->x1; x++) {
            float dx = (float)x + 0.5f - p->cx, d2;
            uint32_t v;
            int in_gap = (e1x * dy - e1y * dx) > 0.0f && (dx * e0y - dy * e0x) > 0.0f;
            if (!in_gap) {
                float d = fast_sqrt(dx * dx + dy * dy) - p->rad;
                d2 = d * d;
            } else {                                 /* en el hueco: la distancia al extremo más cercano */
                float ax = dx - e0x * p->rad, ay = dy - e0y * p->rad, bx = dx - e1x * p->rad, by = dy - e1y * p->rad;
                float da = ax * ax + ay * ay, db = bx * bx + by * by;
                d2 = da < db ? da : db;
            }
            v = coverage(d2, hw);
            if (v)
                blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, v);
        }
    }
}

static void band_glyph(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    const scene_font_slot_t *s = &SCENE_FONT[p->slot];
    const uint8_t *m = s->mask + (uint32_t)p->digit * (uint32_t)(s->w * s->h);
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    for (y = ya; y <= yb; y++)
        for (x = p->x0; x <= p->x1; x++) {
            uint32_t v = m[(y - s->y) * s->w + (x - s->x)];
            if (v)
                blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, v);
        }
}

static void band_text57(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    int i, r, b, x0 = (int)p->cx, ty = (int)p->cy;
    for (i = 0; text57[i]; i++) {
        const uint8_t *g = ui_font57(text57[i]);
        for (r = 0; r < 7; r++) {
            int y = ty + r;
            if (y < y0 || y >= y0 + rows || y >= MOINE_H)
                continue;
            for (b = 0; b < 5; b++) {
                int x = x0 + 6 * i + b;
                if (x >= 0 && x < MOINE_W && (g[r] >> (4 - b) & 1u))
                    blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, 255u);
            }
        }
    }
}

void raster_band(int y0, int rows, uint8_t *rgb)
{
    int i;
    if (rows > RASTER_ROWS)
        rows = RASTER_ROWS;
    for (i = 0; i < MOINE_W * rows * 3; i++)
        rgb[i] = 0;                                  /* fondo #000 */
    for (i = 0; i < nprim; i++) {
        const prim_t *p = &prims[i];
        if (p->y1 < y0 || p->y0 >= y0 + rows)
            continue;
        switch (p->type) {
        case PR_POLY: band_poly(p, y0, rows, rgb); break;
        case PR_DISC: band_disc(p, y0, rows, rgb); break;
        case PR_ARC: band_arc(p, y0, rows, rgb); break;
        case PR_GLYPH: band_glyph(p, y0, rows, rgb); break;
        default: band_text57(p, y0, rows, rgb); break;
        }
    }
}
