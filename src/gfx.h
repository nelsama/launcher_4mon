/* gfx.h - graficos del menu (datos en gfx.c, generado por tools/gen_gfx.mjs) */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

/* --- Tiles de fondo --- */
#define T_BLANK       0x20   /* espacio de la fuente del core (transparente) */
#define T_OPAQUE(c)   ((uint8_t)((c) + 0x60))  /* fuente opaca, $20-$5F -> $80-$BF */
#define T_LOGO        0xC0   /* 72 tiles (24x3): $C0-$FF y, por vuelta, $00-$07 */
#define T_UI          0x08   /* marco: 8 tiles; barra: 5 tiles */
#define T_FR_TL       0x08
#define T_FR_T        0x09
#define T_FR_TR       0x0A
#define T_FR_L        0x0B
#define T_FR_R        0x0C
#define T_FR_BL       0x0D
#define T_FR_B        0x0E
#define T_FR_BR       0x0F
#define T_BAR         0x10   /* +0..+4 = 0, 2, 4, 6 y 8 pixeles llenos.
                              * loader.s usa T_BAR+4 ($14) */
#define UI_TILES      13

/* --- Patrones de sprite --- */
#define SP_STAR       0
#define SP_STAR2      1
#define SP_COUNT      2      /* patrones fijos (estrellas) */
#define SP_ICON       2      /* 4 patrones (16x16): icono, se carga al vuelo */
#define SP_LETTER     6      /* letra sobre el icono; se carga al vuelo */

/* --- Iconos: 4 patrones de 8x8 cada uno (32 bytes por plano) --- */
#define ICON_CHIP     0      /* programa */
#define ICON_TEXT     1      /* hoja con renglones */
#define ICON_DATA     2      /* cilindro */
#define ICON_CONFIG   3      /* engranaje */
#define ICON_MUSIC    4      /* nota */
#define ICON_UNKNOWN  5      /* hoja en blanco */
#define ICON_FOLDER   6      /* carpeta */
#define ICON_COUNT    7

extern const uint8_t gfx_font[512];    /* 1bpp, $20-$5F */
extern const uint8_t gfx_logo[576];        /* 1bpp */
extern const uint8_t gfx_ui0[104], gfx_ui1[104];
extern const uint8_t gfx_spr0[16], gfx_spr1[16];
extern const uint8_t gfx_icon0[ICON_COUNT * 32], gfx_icon1[ICON_COUNT * 32];

#endif
