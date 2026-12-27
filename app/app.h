/* Moine en el FM-1: la mitad del contrato con fm1-base que pone la app (device/unity.c incluye este
 * archivo y después app.c). Todo el firmware es el motor de ../core; esto solo lo conecta. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "MOINE"
#define APP_SPLASH_RGB RGB(242, 150, 60)
#define APP_BLOCK 256u                   /* frames por bloque de audio: 5,8 ms a 44,1 kHz */

/* lo que se guarda en la memoria flash, con su sitio: OBJ_STATE, lo que guarda SAVE (DISENO.md 1: el patrón, el
 * largo, el sonido, el tempo y el swing; 140 bytes, core/moine.c), y la calibración del panel (de la plataforma).
 * Los mismos números que la plantilla de fm1-base: no cambiarlos nunca, o un aparato actualizado leería basura. */
/* OBJ_THEME: el theme elegido con GLO, 1 byte, aparte para no tocar lo de SAVE. */
enum { OBJ_STATE, OBJ_PANEL, OBJ_THEME, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}
#define APP_SPLASH                       /* la pantalla de entrada es la nuestra: app_splash (app.c) */

void app_splash(void);
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* las comprobaciones del simulador de fm1-base (expect debug, volume, octave, mode, saved, cursor, length, tempo, swing,
 * playing, head, voices, notesN = notas del paso N, theme, splash) */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
