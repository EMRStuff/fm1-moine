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
#include "scene_words.h"
#include "scene_letters.h"
#include "splash_font.h"
#include "logo.h"
#include "version.h"

enum { PR_POLY, PR_DISC, PR_ARC, PR_GLYPH, PR_TEXT57, PR_RECT, PR_CHAR, PR_LOGO, PR_SMALL, PR_DIAL };
typedef struct {
    uint8_t type, r, g, b;
    uint8_t alpha;                                   /* globalAlpha, 0..255 */
    uint8_t slot, digit, pad;
    int16_t x0, y0, x1, y1;                          /* la caja que puede tocar (incluida) */
    float w;                                         /* ancho de línea, o radio del círculo */
    uint16_t p0, np;                                 /* los puntos del trazo en pts[] */
    float cx, cy, rad, a0, a1;                       /* círculo y arco */
    float e0x, e0y, e1x, e1y;                        /* el arco: sus dos extremos (cos, sin) */
} prim_t;

#define DIAL_R 17                                    /* la caja de un reloj: su centro y 17 píxeles a cada lado */
#define DIAL_N (2 * DIAL_R)
#define MAXPRIM 480
#define MAXPTS 1280                                  /* (x, y) */
#define MAXSEG 48                                    /* tramos de una línea, como mucho (la cuerda: 48) */
typedef struct {                                     /* la memoria de la pantalla (DISENO.md 7: hay una sola) */
    prim_t prims[MAXPRIM];
    float pts[2 * MAXPTS];
    uint8_t tmp[MOINE_W * RASTER_ROWS * 3];          /* la franja de moine_band (alineada: detrás de los float) */
    uint8_t dial[DIAL_N * DIAL_N];                   /* el arco de los relojes, ya calculado (dl_dial) */
    struct {                                         /* band_poly: los tramos de la línea que se dibuja */
        float sx[MAXSEG], sy[MAXSEG], vx[MAXSEG], vy[MAXSEG], il2[MAXSEG], il[MAXSEG], ivy[MAXSEG], ylo[MAXSEG], yhi[MAXSEG];
        float alo[MAXSEG], ahi[MAXSEG], drow[MOINE_W];
        int act[MAXSEG];
    } seg;
} scene_mem_t;
static scene_mem_t scene_mem;
static int dial_ok;
#define SM (&scene_mem)
#define prims (SM->prims)
#define pts (SM->pts)
static int nprim, npts;

uint8_t *raster_tmp(void) { return SM->tmp; }
static char text57[32];                              /* el texto del modo de depuración (uno solo) */
static void dial_make(void);
static int dl_ry0, dl_ry1, dl_q;

void dl_begin(void)
{
    nprim = npts = 0;
    dl_ry0 = MOINE_H;
    dl_ry1 = -1;
    dl_q = 0;
}

/* Lo quieto (la tira de abajo, DISENO.md 4.8): sus trazos se dibujan en las franjas que se envían, pero no
 * cuentan para las filas que cambian (dl_rows). Quien los dibuja avisa con dl_touch cuando cambian. */
void dl_quiet(int on) { dl_q = on; }
void dl_touch(int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > MOINE_H - 1) y1 = MOINE_H - 1;
    if (y0 < dl_ry0) dl_ry0 = y0;
    if (y1 > dl_ry1) dl_ry1 = y1;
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
    if (!dl_q) {
        if (p->y0 < dl_ry0) dl_ry0 = p->y0;
        if (p->y1 > dl_ry1) dl_ry1 = p->y1;
    }
    return p;
}

/* Optimización (Alberto acepta ~95 % de parecido): un trazo que empieza justo donde acaba el anterior, con
 * casi el mismo color (±MERGE_RGB por canal) y el mismo ancho, se une a él en una sola línea quebrada. Las
 * aristas se dibujan en 32 trozos cortos cada una; casi siempre son del mismo color y se dibujan como una.
 * Diferencia: en las uniones, el borde suavizado se pinta una vez en vez de dos (apenas un poco más fino). */
#ifndef MERGE_RGB
#define MERGE_RGB 2
#endif
#define MERGE_W 0.05f
/* un punto más al final de la línea p. Si sigue recto (el último queda a menos de STRAIGHT píxeles de la recta que va del
 * penúltimo al nuevo), alarga el último tramo en vez de añadir otro: el mismo dibujo con muchos menos tramos */
#define STRAIGHT 0.004f
static void put_point(prim_t *p, float x, float y)
{
    if (p->np >= 2) {
        const float *a = &pts[2 * (npts - 2)];
        float dx = x - a[0], dy = y - a[1], ex = a[2] - a[0], ey = a[3] - a[1], cr = dx * ey - dy * ex;
        if (cr * cr <= STRAIGHT * STRAIGHT * (dx * dx + dy * dy) && dx * ex + dy * ey > 0.0f &&
            ex * ex + ey * ey <= dx * dx + dy * dy) {
            pts[2 * (npts - 1)] = x;
            pts[2 * (npts - 1) + 1] = y;
            return;
        }
    }
    pts[2 * npts] = x;
    pts[2 * npts + 1] = y;
    npts++;
    p->np++;
}

static int near_(int a, int b) { return a - b <= MERGE_RGB && b - a <= MERGE_RGB; }
static int merge_poly(prim_t *p, const float *xy, int n, float width, int r, int g, int b, float alpha)
{
    float e = width * 0.5f + 1.0f, dw = width - p->w;
    int i, a8 = (int)(m_clampf(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    if (p->type != PR_POLY || p->p0 + p->np != npts || p->np + n - 1 > MAXSEG + 1 || npts + n > MAXPTS || a8 != p->alpha || dw > MERGE_W || dw < -MERGE_W ||
        !near_(r, p->r) || !near_(g, p->g) || !near_(b, p->b) ||
        pts[2 * (npts - 1)] != xy[0] || pts[2 * (npts - 1) + 1] != xy[1])
        return 0;
    for (i = 1; i < n; i++) {
        float x = xy[2 * i], y = xy[2 * i + 1];
        int x0 = x - e < 0.0f ? 0 : ifloor(x - e), y0 = y - e < 0.0f ? 0 : ifloor(y - e);
        int x1 = x + e > 239.0f ? 239 : ifloor(x + e), y1 = y + e > 239.0f ? 239 : ifloor(y + e);
        if (x0 < p->x0) p->x0 = (int16_t)x0;
        if (y0 < p->y0) p->y0 = (int16_t)y0;
        if (x1 > p->x1) p->x1 = (int16_t)x1;
        if (y1 > p->y1) p->y1 = (int16_t)y1;
        put_point(p, x, y);
    }
    if (!dl_q) {
        if (p->y0 < dl_ry0) dl_ry0 = p->y0;
        if (p->y1 > dl_ry1) dl_ry1 = p->y1;
    }
    return 1;
}

void dl_poly(const float *xy, int n, float width, int r, int g, int b, float alpha)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, e = width * 0.5f + 1.0f;
    prim_t *p;
    int i;
    if (n < 2 || n > MAXSEG + 1 || npts + n > MAXPTS)
        return;
    if (nprim > 0 && merge_poly(&prims[nprim - 1], xy, n, width, r, g, b, alpha))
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
    p->np = 0;
    for (i = 0; i < n; i++)
        put_point(p, xy[2 * i], xy[2 * i + 1]);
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
    if (p) {
        p->cx = cx; p->cy = cy; p->rad = rad; p->a0 = a0; p->a1 = a1; p->w = width;
        p->e0x = m_cosf(a0); p->e0y = m_sinf(a0); p->e1x = m_cosf(a1); p->e1y = m_sinf(a1);
    }
}

void dl_dial(int cx, int cy, int r, int g, int b)     /* el arco de un reloj, de -120 a 120 grados */
{
    if (!dial_ok)
        dial_make();
    (void)add(PR_DIAL, (float)(cx - DIAL_R), (float)(cy - DIAL_R), (float)(cx + DIAL_R - 1), (float)(cy + DIAL_R - 1), r, g, b, 1.0f);
}

/* las 6 cifras del marcador (0..5), las 2 palabras del recuadro (6 JAM, 7 SEQ) y SAVED (8): la misma letra */
static const scene_font_slot_t *slot_of(int slot) { return slot < 6 ? &SCENE_FONT[slot] : &SCENE_WORD[slot - 6]; }

void dl_saved(void) { dl_glyph(8, 0, 255, 255, 255); }

void dl_word(int seq)
{
    if (seq)
        dl_glyph(7, 0, THEME_R, THEME_G, THEME_B);
    else
        dl_glyph(6, 0, 255, 255, 255);
}

void dl_glyph(int slot, int digit, int r, int g, int b)
{
    const scene_font_slot_t *s = slot_of(slot);
    prim_t *p = add(PR_GLYPH, (float)s->x, (float)s->y, (float)(s->x + s->w - 1), (float)(s->y + s->h - 1), r, g, b, 1.0f);
    if (p) { p->slot = (uint8_t)slot; p->digit = (uint8_t)digit; }
}

/* un rectángulo relleno de x0 a x1 y de y0 a y1 (bordes con decimales: suavizados por el área cubierta) */
void dl_rect(float x0, float y0, float x1, float y1, int r, int g, int b)
{
    prim_t *p;
    if (x1 <= x0 || y1 <= y0)
        return;
    p = add(PR_RECT, x0, y0, x1 - 0.001f, y1 - 0.001f, r, g, b, 1.0f);
    if (p) { p->cx = x0; p->cy = y0; p->rad = x1; p->a0 = y1; }
}

/* una letra de las notas (scene_letters.h) con su texto empezando en (x, y): devuelve 0 si no la hay */
static int dl_char(int x, int y, char ch, int r, int g, int b)
{
    static const char CH[] = SCENE_LETTER_CHARS;
    int k;
    prim_t *p;
    for (k = 0; CH[k] && CH[k] != ch; k++)
        ;
    if (!CH[k])
        return 0;
    x += SCENE_LETTER_DX;
    y += SCENE_LETTER_DY;
    p = add(PR_CHAR, (float)x, (float)y, (float)(x + SCENE_LETTER_W - 1), (float)(y + SCENE_LETTER_H - 1), r, g, b, 1.0f);
    if (p) { p->digit = (uint8_t)k; p->cx = (float)x; p->cy = (float)y; }
    return 1;
}

/* un texto con las letras de las notas centrado en cx (cada letra en su píxel redondeado) */
void dl_text_right(float rx, int y, const char *s, int r, int g, int b)
{
    int n = 0, i;
    float x0;
    while (s[n]) n++;
    x0 = m_floorf(rx - (float)n * SCENE_LETTER_ADV + 0.5f);   /* (empieza en un píxel entero) */
    for (i = 0; i < n; i++)
        dl_char((int)m_floorf(x0 + (float)i * SCENE_LETTER_ADV + 0.5f), y, s[i], r, g, b);
}

/* ---- la pantalla de entrada ------------------------------------------------------------------------
 * El color del theme en toda la pantalla (el azul es el del logotipo), el logotipo en blanco en el
 * centro, algo subido; debajo, una barra de carga que al llenarse se cambia por "press any button"; y abajo del
 * todo la versión a la izquierda y la firma a la derecha. */
#define SPLASH_LOGO_H 116.0f                         /* lo que mide el logotipo de alto, en píxeles */
#define SPLASH_LOGO_X 114.0f                         /* su centro: 6 px a la izquierda del de la pantalla, porque
                                                      * pesa más por la derecha (Alberto, 27/12/2026) */
#define SPLASH_LOGO_Y 98.0f
#define SPLASH_MARGIN 10                             /* el mismo margen que el tempo */
#define SPLASH_TEXT_Y 227

static void small_text(int x, int y, const char *s)  /* en blanco; cada letra avanza SPLASH_LETTER_ADV píxeles justos */
{
    static const char CH[] = SPLASH_LETTER_CHARS;
    for (; *s; s++, x += (int)(SPLASH_LETTER_ADV + 0.5f)) {
        int k, x0 = x + SPLASH_LETTER_DX, y0 = y + SPLASH_LETTER_DY;
        prim_t *p;
        for (k = 0; CH[k] && CH[k] != *s; k++)
            ;
        if (!CH[k])
            continue;                                /* (el espacio) */
        p = add(PR_SMALL, (float)x0, (float)y0, (float)(x0 + SPLASH_LETTER_W - 1), (float)(y0 + SPLASH_LETTER_H - 1), 255, 255, 255, 1.0f);
        if (p) { p->digit = (uint8_t)k; p->cx = (float)x0; p->cy = (float)y0; }
    }
}

void dl_splash(int bar)
{
    static const char BY[] = "by mxnk.mxnk";
    float s = SPLASH_LOGO_H / (float)LOGO_H, hw = (float)LOGO_W * 0.5f * s + 1.0f, hh = SPLASH_LOGO_H * 0.5f + 1.0f;
    prim_t *p;
    dl_begin();
    dl_rect(0.0f, 0.0f, (float)MOINE_W, (float)MOINE_H, THEME_R, THEME_G, THEME_B);
    p = add(PR_LOGO, SPLASH_LOGO_X - hw, SPLASH_LOGO_Y - hh, SPLASH_LOGO_X + hw, SPLASH_LOGO_Y + hh, 255, 255, 255, 1.0f);
    if (p) { p->cx = SPLASH_LOGO_X; p->cy = SPLASH_LOGO_Y; p->rad = s; }
    if (bar >= SPLASH_BAR_W) {
        static const char ASK[] = "press any button";
        small_text((MOINE_W - (int)(sizeof ASK - 1u) * (int)(SPLASH_LETTER_ADV + 0.5f)) / 2, SPLASH_ASK_Y, ASK);
    } else {   /* la barra: la pista, el fondo algo más claro (blanco al 25 %), y lo cargado en blanco; como las de CPU y batería */
        float x0 = (float)((MOINE_W - SPLASH_BAR_W) / 2), y = (float)SPLASH_BAR_Y, y1 = y + (float)SPLASH_BAR_H;
        dl_rect(x0 + (float)bar, y, x0 + (float)SPLASH_BAR_W, y1, THEME_R + (255 - THEME_R) / 4,
                THEME_G + (255 - THEME_G) / 4, THEME_B + (255 - THEME_B) / 4);
        dl_rect(x0, y, x0 + (float)bar, y1, 255, 255, 255);
    }
    small_text(SPLASH_MARGIN, SPLASH_TEXT_Y, "moine_v" MOINE_VERSION);
    small_text(MOINE_W - SPLASH_MARGIN - (int)(sizeof BY - 1u) * (int)(SPLASH_LETTER_ADV + 0.5f), SPLASH_TEXT_Y, BY);
}

/* ---- reiniciar (GLO 5 s): pantalla limpia, la pregunta y sus dos respuestas; abajo, el reloj de KNOB4 en su sitio de siempre, el
 * único mando que cuenta: la aguja se inclina hacia la respuesta elegida */
#define ASK_Y 78                                     /* la pregunta */
#define ASK_BTN_Y 108.0f                             /* los dos botones, a los lados del centro */
#define ASK_BTN_W 76.0f
#define ASK_BTN_H 34.0f
#define ASK_BTN_GAP 16.0f
#define ASK_GREY 48                                  /* sin elegir: el gris de las casillas del grid */

static void ask_button(float x, const char *s, int lit)
{
    int n = 0;
    while (s[n]) n++;
    dl_rect(x, ASK_BTN_Y, x + ASK_BTN_W, ASK_BTN_Y + ASK_BTN_H, lit ? THEME_R : ASK_GREY, lit ? THEME_G : ASK_GREY, lit ? THEME_B : ASK_GREY);
    small_text((int)x + ((int)ASK_BTN_W - n * (int)(SPLASH_LETTER_ADV + 0.5f)) / 2, (int)(ASK_BTN_Y + ASK_BTN_H * 0.5f) - 6, s);
}

void dl_ask(int sel)
{
    static const char Q[] = "reset everything?";
    float x = 204.0f, y = 207.0f, h = (float)sel * 40.0f * M_PI_F / 180.0f, xy[4];
    dl_begin();
    small_text((MOINE_W - (int)(sizeof Q - 1u) * (int)(SPLASH_LETTER_ADV + 0.5f)) / 2, ASK_Y, Q);
    ask_button((float)MOINE_W * 0.5f - ASK_BTN_GAP * 0.5f - ASK_BTN_W, "yes", sel < 0);
    ask_button((float)MOINE_W * 0.5f + ASK_BTN_GAP * 0.5f, "no", sel > 0);
    dl_dial(204, 207, THEME_R * 55 / 100, THEME_G * 55 / 100, THEME_B * 55 / 100);
    xy[0] = x + m_sinf(h) * 4.0f; xy[1] = y - m_cosf(h) * 4.0f;
    xy[2] = x + m_sinf(h) * 14.0f; xy[3] = y - m_cosf(h) * 14.0f;
    dl_poly(xy, 2, 2.6f, 255, 255, 255, 1.0f);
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
    float a;
    if (c == 255u && p->alpha == 255u) {             /* tapado del todo: el color tal cual */
        px[0] = p->r; px[1] = p->g; px[2] = p->b;
        return;
    }
    if (p->alpha == 255u) {                          /* lo normal: con enteros, redondeando igual */
        uint32_t k = 255u - c, r = px[0] * k + p->r * c + 128u, g = px[1] * k + p->g * c + 128u, b = px[2] * k + p->b * c + 128u;
        px[0] = (uint8_t)((r + (r >> 8)) >> 8);      /* = r / 255, exacto */
        px[1] = (uint8_t)((g + (g >> 8)) >> 8);
        px[2] = (uint8_t)((b + (b >> 8)) >> 8);
        return;
    }
    a = (float)(c * p->alpha) * (1.0f / 65025.0f);
    px[0] = (uint8_t)((float)px[0] + ((float)p->r - (float)px[0]) * a + 0.5f);
    px[1] = (uint8_t)((float)px[1] + ((float)p->g - (float)px[1]) * a + 0.5f);
    px[2] = (uint8_t)((float)px[2] + ((float)p->b - (float)px[2]) * a + 0.5f);
}

static float fast_sqrt(float x)                      /* raíz sin divisiones (error relativo < 5e-6) */
{
    union { float f; uint32_t u; } v;
    float y;
    v.f = x;
    v.u = 0x5F3759DFu - (v.u >> 1);                  /* 1/raíz aproximada, y dos vueltas de Newton */
    y = v.f;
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

static void span_px(float lo, float hi, const prim_t *p, int *xa, int *xb)   /* centros x + 0,5 en [lo, hi] */
{
    int a = ifloor(lo - 0.5f) + 1, b = ifloor(hi - 0.5f);
    if (a < p->x0) a = p->x0;
    if (b > p->x1) b = p->x1;
    *xa = a;
    *xb = b;
}

/* una línea quebrada. Por tramo, lo que no cambia de un píxel a otro se calcula antes. A lo largo de una fila, la distancia a la
 * recta del tramo (c) y por dónde va (t: 0 un extremo, 1 el otro) cambian siempre lo mismo de un píxel al siguiente: basta con
 * sumar; solo en las puntas redondas hay que medir hasta el extremo. Si varios tramos tocan la fila cuenta el más cercano
 * (= cobertura máxima, como un camino del canvas: cada píxel se pinta una vez) */
static void band_poly(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    const float *q = &pts[2 * p->p0];
    float hw = p->w * 0.5f, R = hw + 0.5f, R2 = R * R, in = hw - 0.5f, in2 = in > 0.0f ? in * in : -1.0f;
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1;
    float *sx = SM->seg.sx, *sy = SM->seg.sy, *vx = SM->seg.vx, *vy = SM->seg.vy, *il2 = SM->seg.il2, *il = SM->seg.il;
    float *ivy = SM->seg.ivy, *ylo = SM->seg.ylo, *yhi = SM->seg.yhi, *drow = SM->seg.drow;
    float *alo = SM->seg.alo, *ahi = SM->seg.ahi;    /* los tramos de la fila (act): su trozo */
    int *act = SM->seg.act, ns = 0, x, y, k, m;
    float top = (float)ya + 0.5f, bot = (float)yb + 0.5f;
    for (k = 0; k + 1 < p->np; k++) {                /* solo los tramos que tocan esta franja */
        float x0 = q[2 * k], yy = q[2 * k + 1], dx = q[2 * k + 2] - x0, dy = q[2 * k + 3] - yy, l2;
        float lo = (dy < 0.0f ? yy + dy : yy) - R, hi = (dy > 0.0f ? yy + dy : yy) + R;
        if (hi < top || lo > bot)
            continue;
        sx[ns] = x0; sy[ns] = yy; vx[ns] = dx; vy[ns] = dy; ylo[ns] = lo; yhi[ns] = hi;
        l2 = dx * dx + dy * dy;
        il2[ns] = l2 > 0.0f ? 1.0f / l2 : 0.0f;
        il[ns] = l2 > 0.0f ? il2[ns] * fast_sqrt(l2) : 0.0f;   /* 1 / largo */
        ivy[ns] = dy != 0.0f ? 1.0f / dy : 0.0f;
        ns++;
    }
    for (y = ya; y <= yb; y++) {
        float yc = (float)y + 0.5f, lo = 1e30f, hi = -1e30f;
        uint8_t *row = &rgb[(y - y0) * MOINE_W * 3];
        int na = 0, xa, xb;
        for (k = 0; k < ns; k++) {                   /* la parte del tramo a menos de R en vertical, ± R */
            float t0 = 0.0f, t1 = 1.0f, xl, xh;
            if (yc < ylo[k] || yc > yhi[k])
                continue;
            if (vy[k] != 0.0f) {
                t0 = (yc - R - sy[k]) * ivy[k];
                t1 = (yc + R - sy[k]) * ivy[k];
                if (t0 > t1) { float tt = t0; t0 = t1; t1 = tt; }
                if (t0 < 0.0f) t0 = 0.0f;
                if (t1 > 1.0f) t1 = 1.0f;
                if (t0 > t1) continue;
            } else if (yc - sy[k] > R || sy[k] - yc > R)
                continue;
            xl = sx[k] + vx[k] * t0;
            xh = sx[k] + vx[k] * t1;
            if (xl > xh) { float tt = xl; xl = xh; xh = tt; }
            xl -= R; xh += R;
            if (xl < lo) lo = xl;
            if (xh > hi) hi = xh;
            alo[na] = xl;
            ahi[na] = xh;
            act[na++] = k;
        }
        if (!na)
            continue;
        span_px(lo, hi, p, &xa, &xb);
        if (na > 1)
            for (x = xa; x <= xb; x++)
                drow[x] = 1e30f;
        for (m = 0; m < na; m++) {
            int sa = xa, sb = xb;
            float wy, wx, s, ds, cc, dc;
            uint8_t *px;
            k = act[m];
            if (na > 1)
                span_px(alo[m], ahi[m], p, &sa, &sb);
            wx = (float)sa + 0.5f - sx[k];
            wy = yc - sy[k];
            s = (wx * vx[k] + wy * vy[k]) * il2[k];  /* por dónde del tramo, */
            ds = vx[k] * il2[k];
            cc = (wx * vy[k] - wy * vx[k]) * il[k];  /* y a qué distancia de su recta */
            dc = vy[k] * il[k];
            px = &row[sa * 3];
            for (x = sa; x <= sb; x++, s += ds, cc += dc, px += 3) {
                float d2;
                if (s >= 0.0f && s <= 1.0f && il2[k] > 0.0f) {
                    if (na == 1) {                   /* lo más normal: un solo tramo, y sin raíces */
                        float d = R - (cc < 0.0f ? -cc : cc);
                        if (d > 0.0f)
                            blend(px, p, d >= 1.0f ? 255u : (uint32_t)(d * 255.0f + 0.5f));
                        continue;
                    }
                    d2 = cc * cc;
                } else {                             /* la punta redonda */
                    float ex = (float)x + 0.5f - sx[k], ey = wy;
                    if (s > 0.0f) { ex -= vx[k]; ey -= vy[k]; }
                    d2 = ex * ex + ey * ey;
                }
                if (na > 1) {
                    if (d2 < drow[x]) drow[x] = d2;
                } else if (d2 < R2)
                    blend(px, p, d2 <= in2 ? 255u : coverage(d2, hw));
            }
        }
        if (na > 1)
            for (x = xa; x <= xb; x++) {
                float d2 = drow[x];
                if (d2 < R2)
                    blend(&row[x * 3], p, d2 <= in2 ? 255u : coverage(d2, hw));
            }
    }
}

static void band_disc(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    float out = p->rad + 0.5f, in = p->rad - 0.5f, out2 = out * out, in2 = in > 0.0f ? in * in : -1.0f;
    for (y = ya; y <= yb; y++) {
        float dy = (float)y + 0.5f - p->cy, h2 = out2 - dy * dy, h;
        int xa, xb;
        if (h2 <= 0.0f)
            continue;
        h = fast_sqrt(h2);                           /* la fila corta el círculo en cx ± h */
        xa = ifloor(p->cx - h - 0.5f) + 1;
        xb = ifloor(p->cx + h - 0.5f);
        if (xa < p->x0) xa = p->x0;
        if (xb > p->x1) xb = p->x1;
        for (x = xa; x <= xb; x++) {
            float dx = (float)x + 0.5f - p->cx, d2 = dx * dx + dy * dy, c;
            if (d2 >= out2)
                continue;
            c = d2 <= in2 ? 1.0f : out - fast_sqrt(d2);
            blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, (uint32_t)(c * 255.0f + 0.5f));
        }
    }
}

/* el arco del canvas: de a0 a a1 en el sentido de las agujas del reloj (y hacia abajo), de cualquier largo */
static void band_arc(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    float hw = p->w * 0.5f, e0x = p->e0x, e0y = p->e0y, e1x = p->e1x, e1y = p->e1y;
    int small = p->a1 - p->a0 < M_PI_F;              /* menos de media vuelta: el hueco es lo que no está entre las puntas */
    float ro = p->rad + hw + 0.5f, ri = p->rad - hw - 0.5f, ro2 = ro * ro, ri2 = ri > 0.0f ? ri * ri : -1.0f;
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    for (y = ya; y <= yb; y++) {
        float dy = (float)y + 0.5f - p->cy, h2 = ro2 - dy * dy, k2 = ri2 - dy * dy, h;
        int xa, xb, ha = MOINE_W, hb = 0;                /* de xa a xb, saltando el hueco de dentro, ha..hb */
        if (h2 <= 0.0f)
            continue;
        h = fast_sqrt(h2) + 1.0f;                        /* (1 px de más a cada lado: decide la distancia) */
        xa = ifloor(p->cx - h);
        xb = ifloor(p->cx + h);
        if (xa < p->x0) xa = p->x0;
        if (xb > p->x1) xb = p->x1;
        if (k2 > 4.0f) {
            h = fast_sqrt(k2) - 1.0f;
            ha = ifloor(p->cx - h) + 1;
            hb = ifloor(p->cx + h) - 1;
        }
        for (x = xa; x <= xb; x++) {
            if (x == ha && hb > ha)
                x = hb;
            float dx = (float)x + 0.5f - p->cx, d2 = dx * dx + dy * dy;
            uint32_t v;
            int in_gap;
            if (d2 >= ro2 || d2 <= ri2)                  /* lejos del anillo: ni el arco ni sus puntas */
                continue;
            in_gap = small ? (e0x * dy - e0y * dx) < 0.0f || (dx * e1y - dy * e1x) < 0.0f
                           : (e1x * dy - e1y * dx) > 0.0f && (dx * e0y - dy * e0x) > 0.0f;
            if (!in_gap) {
                float d = fast_sqrt(d2) - p->rad;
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

/* el arco de un reloj de mando: siempre el mismo dibujo en un sitio entero, así que su cobertura se calcula una vez */
static void dial_make(void)
{
    static const prim_t WHITE = {.type = PR_ARC, .r = 255, .g = 255, .b = 255, .alpha = 255};
    prim_t p = WHITE;
    uint8_t *tmp = SM->tmp;
    int x, y, h;
    p.x0 = 0; p.y0 = 0; p.x1 = DIAL_N - 1; p.y1 = DIAL_N - 1;
    p.cx = p.cy = (float)DIAL_R; p.rad = DIAL_RAD; p.w = DIAL_W;
    p.a0 = -210.0f * M_PI_F / 180.0f; p.a1 = 30.0f * M_PI_F / 180.0f;
    p.e0x = m_cosf(p.a0); p.e0y = m_sinf(p.a0); p.e1x = m_cosf(p.a1); p.e1y = m_sinf(p.a1);
    for (y = 0; y < DIAL_N; y += h) {                /* por franjas, con la memoria de siempre */
        h = DIAL_N - y < RASTER_ROWS ? DIAL_N - y : RASTER_ROWS;
        for (x = 0; x < h * MOINE_W * 3; x++) tmp[x] = 0;
        band_arc(&p, y, h, tmp);
        for (x = 0; x < h * DIAL_N; x++)
            SM->dial[y * DIAL_N + x] = tmp[(x / DIAL_N * MOINE_W + x % DIAL_N) * 3];
    }
    dial_ok = 1;
}

static void band_dial(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    for (y = ya; y <= yb; y++) {
        const uint8_t *m = &SM->dial[(y - p->y0) * DIAL_N];
        uint8_t *px = &rgb[((y - y0) * MOINE_W + p->x0) * 3];
        for (x = 0; x < DIAL_N; x++, px += 3)
            if (m[x])
                blend(px, p, m[x]);
    }
}

static void band_glyph(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    const scene_font_slot_t *s = slot_of(p->slot);
    const uint8_t *m = s->mask + (uint32_t)p->digit * (uint32_t)(s->w * s->h);
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    for (y = ya; y <= yb; y++)
        for (x = p->x0; x <= p->x1; x++) {
            uint32_t v = m[(y - s->y) * s->w + (x - s->x)];
            if (v)
                blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, v);
        }
}

static float overlap(float a0, float a1, float lo)   /* cuánto de [lo, lo + 1] cae en [a0, a1] */
{
    float x0 = a0 > lo ? a0 : lo, x1 = a1 < lo + 1.0f ? a1 : lo + 1.0f;
    return x1 > x0 ? x1 - x0 : 0.0f;
}

static void band_rect(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y;
    float ca = overlap(p->cx, p->rad, (float)p->x0), cb = overlap(p->cx, p->rad, (float)p->x1);   /* los bordes */
    for (y = ya; y <= yb; y++) {
        float cy = overlap(p->cy, p->a0, (float)y);
        uint32_t c = (uint32_t)(cy * 255.0f + 0.5f);
        uint8_t *px = &rgb[((y - y0) * MOINE_W + p->x0) * 3];
        if (!c)
            continue;
        for (x = p->x0; x <= p->x1; x++, px += 3) {   /* por dentro, la cobertura de la fila; en los bordes, menos */
            uint32_t cx = x == p->x0 ? (uint32_t)(cy * ca * 255.0f + 0.5f) : x == p->x1 ? (uint32_t)(cy * cb * 255.0f + 0.5f) : c;
            if (cx)
                blend(px, p, cx);
        }
    }
}

/* el logotipo (logo.h): contornos cerrados, regla par-impar. Cada fila son 4 líneas finas; en cada una, los
 * cruces con los contornos, ordenados de dos en dos, cubren un trozo de cada píxel */
static void band_logo(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1, x, y, k;
    float *cov = SM->seg.drow, inv = 1.0f / p->rad;
    for (y = ya; y <= yb; y++) {
        for (x = p->x0; x <= p->x1; x++)
            cov[x] = 0.0f;
        for (k = 0; k < 4; k++) {
            float yl = ((float)y + 0.125f + 0.25f * (float)k - p->cy) * inv, xs[24];
            int n = 0, l, i, first = 0;
            for (l = 0; l < LOGO_LOOPS; l++) {
                int cnt = LOGO_N[l];
                for (i = 0; i < cnt; i++) {
                    const int16_t *a = LOGO_XY[first + i], *b = LOGO_XY[first + (i + 1 < cnt ? i + 1 : 0)];
                    float ay = (float)a[1], by = (float)b[1], xc;
                    int j;
                    if ((ay <= yl) == (by <= yl) || n >= 24)
                        continue;
                    xc = p->cx + p->rad * ((float)a[0] + (float)(b[0] - a[0]) * (yl - ay) / (by - ay));
                    for (j = n++; j > 0 && xs[j - 1] > xc; j--)
                        xs[j] = xs[j - 1];
                    xs[j] = xc;
                }
                first += cnt;
            }
            for (i = 0; i + 1 < n; i += 2) {
                int xa = ifloor(xs[i]), xb = ifloor(xs[i + 1]);
                if (xa < p->x0) xa = p->x0;
                if (xb > p->x1) xb = p->x1;
                for (x = xa; x <= xb; x++)
                    cov[x] += 0.25f * overlap(xs[i], xs[i + 1], (float)x);
            }
        }
        for (x = p->x0; x <= p->x1; x++) {
            uint32_t c = (uint32_t)(m_clampf(cov[x], 0.0f, 1.0f) * 255.0f + 0.5f);
            if (c)
                blend(&rgb[((y - y0) * MOINE_W + x) * 3], p, c);
        }
    }
}

static void band_char(const prim_t *p, int y0, int rows, uint8_t *rgb)
{
    const uint8_t *m = p->type == PR_SMALL ? &SPLASH_LETTER[p->digit][0][0] : &SCENE_LETTER[p->digit][0][0];
    int w = p->type == PR_SMALL ? SPLASH_LETTER_W : SCENE_LETTER_W;
    int ox = (int)p->cx, oy = (int)p->cy, x, y;
    int ya = p->y0 > y0 ? p->y0 : y0, yb = p->y1 < y0 + rows - 1 ? p->y1 : y0 + rows - 1;
    for (y = ya; y <= yb; y++)
        for (x = p->x0; x <= p->x1; x++) {
            uint32_t v = m[(y - oy) * w + (x - ox)];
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

/* En cada fila, de qué píxel a qué píxel puede haber algo (la unión de las cajas de lo que la toca). Fuera
 * de ahí todo es negro: no se borra ni se dibuja, y moine_band lo rellena de negro sin convertir colores. */
static int16_t span_a[RASTER_ROWS], span_b[RASTER_ROWS];

void raster_span(int r, int *xa, int *xb) { *xa = span_a[r]; *xb = span_b[r]; }

void raster_band(int y0, int rows, uint8_t *rgb)
{
    int i, r;
    if (rows > RASTER_ROWS)
        rows = RASTER_ROWS;
    for (r = 0; r < rows; r++) {
        span_a[r] = MOINE_W;
        span_b[r] = -1;
    }
    for (i = 0; i < nprim; i++) {
        const prim_t *p = &prims[i];
        int ra = p->y0 - y0, rb = p->y1 - y0;
        if (rb < 0 || ra >= rows)
            continue;
        if (ra < 0) ra = 0;
        if (rb > rows - 1) rb = rows - 1;
        for (r = ra; r <= rb; r++) {
            if (p->x0 < span_a[r]) span_a[r] = p->x0;
            if (p->x1 > span_b[r]) span_b[r] = p->x1;
        }
    }
    for (r = 0; r < rows; r++) {                     /* fondo #000, solo donde hace falta; de 4 en 4 píxeles (3 palabras) */
        uint8_t *row = &rgb[r * MOINE_W * 3];
        if (span_b[r] < span_a[r])
            continue;
        span_a[r] = (int16_t)(span_a[r] & ~3);
        span_b[r] = (int16_t)(span_b[r] | 3);
        if (((uintptr_t)row & 3u) == 0u) {
            word_t *w = (word_t *)(void *)&row[span_a[r] * 3], *end = (word_t *)(void *)&row[(span_b[r] + 1) * 3];
            while (w < end) *w++ = 0u;
        } else
            for (i = span_a[r] * 3; i <= span_b[r] * 3 + 2; i++)
                row[i] = 0;
    }
    for (i = 0; i < nprim; i++) {
        const prim_t *p = &prims[i];
        if (p->y1 < y0 || p->y0 >= y0 + rows)
            continue;
        switch (p->type) {
        case PR_POLY: band_poly(p, y0, rows, rgb); break;
        case PR_DISC: band_disc(p, y0, rows, rgb); break;
        case PR_ARC: band_arc(p, y0, rows, rgb); break;
        case PR_DIAL: band_dial(p, y0, rows, rgb); break;
        case PR_GLYPH: band_glyph(p, y0, rows, rgb); break;
        case PR_RECT: band_rect(p, y0, rows, rgb); break;
        case PR_LOGO: band_logo(p, y0, rows, rgb); break;
        case PR_SMALL:
        case PR_CHAR: band_char(p, y0, rows, rgb); break;
        default: band_text57(p, y0, rows, rgb); break;
        }
    }
}
