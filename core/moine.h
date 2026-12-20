/* Moine - firmware para el M-VAVE FM-1. La cara pública del motor portable.
 *
 * El motor (core/) no sabe nada del hardware. Un "port" le pasa el panel (teclas, botones, giros de
 * las ruedas), le pide audio y le pide dibujar la pantalla. Tres ports lo usan sin cambiarlo:
 *   app/        el FM-1, sobre fm1-base
 *   port/host/  pruebas en el ordenador: escribe WAV e imágenes
 *   port/web/   el simulador del navegador (Emscripten)
 *
 * Reglas del motor: C99, float de precisión simple, sin libc, sin malloc. */
#pragma once
#include <stdint.h>

#define MOINE_W 240
#define MOINE_H 240
#define MOINE_NKEYS 27                  /* F3 .. G5 */
#define MOINE_NKNOBS 4

/* el panel, en el orden de fm1-base (plat.h B_* y EN_*): el port del aparato lo pasa tal cual */
enum { MOINE_BTN_FX, MOINE_BTN_SEL, MOINE_BTN_ENV, MOINE_BTN_LFO, MOINE_BTN_EDIT, MOINE_BTN_GLO,
       MOINE_BTN_HOME, MOINE_BTN_SAVE, MOINE_BTN_ARP, MOINE_BTN_SEQ, MOINE_BTN_PLAY, MOINE_BTN_REC,
       MOINE_BTN_OCTDN, MOINE_BTN_OCTUP, MOINE_NBTN };
enum { MOINE_ENC_SELECT, MOINE_ENC_ALGO, MOINE_ENC_PRESET, MOINE_ENC_K1, MOINE_ENC_K2, MOINE_ENC_K3,
       MOINE_ENC_K4, MOINE_NENC };

void moine_init(uint32_t sample_rate);

/* lado del bucle principal (el panel) */
void moine_key(int key, int down, int velocity);     /* key 0 = F3; velocity 1..127 */
void moine_button(int btn, int down);
void moine_encoder(int enc, int detents);            /* + = sentido horario */
void moine_midi(uint8_t status, uint8_t d1, uint8_t d2);   /* notas, CC 20-23 = K1-K4, CC 123 = silencio */
void moine_panic(void);                              /* todo en silencio ya */
void moine_toast(const char *text);                  /* un mensaje corto del port en pantalla (mayúsculas) */

/* lado del audio: n frames estéreo, con signo, 24 bits dentro de int32 (el formato de fm1-base) */
void moine_render(int32_t *lr, uint32_t n);

/* la pantalla: devuelve 1 si el dibujo cambió y hay que enviarlo */
int moine_frame(uint32_t now_ms);
const uint8_t *moine_framebuffer(void);             /* 240 x 240 índices de color */
const uint16_t *moine_palette(void);                /* 16 colores RGB565 */

/* luces */
uint32_t moine_key_leds(void);                       /* bit k = tecla k */
uint32_t moine_button_leds(void);                    /* bit b = MOINE_BTN_b */

/* lo que se guarda: un bloque de bytes */
const void *moine_state(uint32_t *size);
int moine_state_load(const void *blob, uint32_t size);   /* 0 = aceptado */
int moine_state_dirty(void);                         /* cambió desde el último guardado */
void moine_state_saved(void);

/* modo de depuración: SEL mantenido + HOME lo enciende y lo apaga. Encendido, la pantalla muestra el % de
 * CPU que gasta el audio, que mide el port (el motor no sabe de relojes): avg y max en décimas de %. */
int moine_debug(void);                               /* 1 = encendido */
void moine_cpu(int avg_tenths, int max_tenths);

/* para pruebas y simuladores */
int moine_preset(void);
int moine_ratio(void);                               /* 0..7: la razón del modulador (ALGO) */
int moine_knob(int k);                               /* 0..127 */
int moine_octave(void);                              /* -2..+2 */
int moine_voices_active(void);
const char *moine_preset_name(int p);
const char *moine_toast_now(void);                   /* "" si no hay */
