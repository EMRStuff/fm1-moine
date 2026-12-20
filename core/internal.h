/* Moine: lo que comparten las partes del motor (no es parte de la cara pública). */
#pragma once
#include <stdint.h>
#include "moine.h"

/* ---- la pantalla (ui.c) ----------------------------------------------------------------------- */
void ui_init(void);
void ui_draw(uint32_t now_ms);
extern char g_toast[20];
extern uint32_t g_toast_until;
extern int g_debug, g_cpu_avg, g_cpu_max;            /* modo de depuración; CPU del audio en décimas de % */
