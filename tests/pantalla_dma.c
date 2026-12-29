/* La pantalla del FM-1 de verdad: lcd_blit no copia la franja, la deja enviándose y vuelve; la memoria de la que sale no
 * se puede tocar hasta la siguiente llamada, que espera. El simulador de fm1-base copia al momento y no lo ve.
 * Aquí el envío lee la memoria lo más tarde posible: si app.c la reutiliza antes de tiempo, la imagen sale mezclada.
 * Compara lo que quedaría en el cristal con lo que el motor dibuja, fotograma a fotograma. (tests/run_tests.sh) */
#include <stdio.h>
#include <string.h>
#define PLAT_HOST 1
#include "../app/app.h"
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px);
#include "../app/app.c"

static uint16_t glass[240 * 240], want[240 * 240];
static const uint16_t *busy;                         /* la franja que se está enviando */
static uint32_t busy_y, busy_h;
static uint32_t ms, keys, buttons;

static void finish(void)
{
    if (busy)
        memcpy(&glass[busy_y * 240u], busy, busy_h * 240u * 2u);
    busy = 0;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    (void)x; (void)w;
    finish();                                        /* espera a la anterior */
    busy = px; busy_y = y; busy_h = h;
}

uint32_t plat_ms(void) { return ms; }
uint32_t plat_ticks24(void) { return ms * 24000u; }
uint32_t plat_keys(void) { return keys; }
uint32_t plat_buttons(void) { return buttons; }
int32_t plat_enc(int k) { return k == EN_K1 && ms / 40u % 3u == 0u ? 1 : 0; }
uint32_t plat_master(void) { return 3000u; }
int plat_midi_in(uint32_t *p, int *port) { (void)p; (void)port; return 0; }
int plat_battery(void) { return 3; }
void plat_glow(int on) { (void)on; }
void plat_leds(uint32_t a, uint32_t b) { (void)a; (void)b; }
void plat_lights_mid(uint32_t b, uint32_t k) { (void)b; (void)k; }
uint32_t plat_lock(void) { return 0; }
void plat_unlock(uint32_t f) { (void)f; }
int plat_store_load(uint32_t o, void *p, uint32_t n) { (void)o; (void)p; (void)n; return -1; }
int plat_store_save(uint32_t o, const void *p, uint32_t n) { (void)o; (void)p; (void)n; return 0; }

int main(void)
{
    static int32_t lr[512];
    int f, i, bad = 0;
    app_splash();
    app_init();
    moine_splash();
    app_ui_init();
    for (f = 0; f < 400; f++) {
        ms += 40u;
        keys = f > 90 && f / 8 % 2 ? 1u << (f / 16 % 27) : 0u;
        buttons = f == 80 || f == 100 ? 1u << B_PLAY : f == 200 ? 1u << B_EDIT : f == 300 ? 1u << B_GLO : 0u;
        for (i = 0; i < 7; i++)
            app_render(lr, 256u, 2000u);
        app_frame();
        finish();
        moine_band(0, 240, want);
        for (i = 0; i < 240 * 240; i++)
            if (glass[i] != (uint16_t)(want[i] >> 8 | want[i] << 8)) {
                if (!bad++)
                    printf("  FALLO: fotograma %d, la pantalla no es lo dibujado (punto %d, %d)\n", f, i % 240, i / 240);
                break;
            }
    }
    printf("pantalla con envío en segundo plano: %d fotogramas, %d mal\n", f, bad);
    return bad != 0;
}
