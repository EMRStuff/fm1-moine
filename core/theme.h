/* Moine: los colores, en un solo sitio. Un theme es un color base (la figura, los relojes, el swing, SEQ, la
 * batería) y su brillo (hacia dónde va la figura al vibrar). El blanco, los grises y el negro no cambian.
 * Para añadir un theme: una línea más en THEMES (al final: lo guardado es su número) y su nombre en el enum. */
#pragma once
#include <stdint.h>

#define LOGO_BLUE_R 0x0D                             /* el azul del logotipo: #0D97C6 */
#define LOGO_BLUE_G 0x97
#define LOGO_BLUE_B 0xC6

enum { THEME_AZUL, THEME_ROSA, THEME_DORADO, NTHEMES };
#define THEME_DEFAULT THEME_AZUL

typedef struct { uint8_t c[3], hi[3]; } theme_t;     /* RGB: el base y el brillo */
static const theme_t THEMES[NTHEMES] = {
    {{LOGO_BLUE_R, LOGO_BLUE_G, LOGO_BLUE_B}, {0xC2, 0xE5, 0xF1}},   /* azul: #0D97C6, brillo #C2E5F1 */
    {{0xFF, 0x8C, 0xE2}, {0xFF, 0xE2, 0xF7}},                        /* rosa: #FF8CE2, brillo #FFE2F7 */
    {{0xE6, 0xAC, 0x27}, {0xFF, 0xF0, 0xCC}},                        /* dorado: #E6AC27, brillo #FFF0CC */
};
