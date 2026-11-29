/**
 * ============================================================================
 * APP LAUNCHER - Lanzador de aplicaciones para Monitor 6502 (v2.9.0+)
 * ============================================================================
 *
 * Lista los binarios de la SD y ejecuta el elegido. Salida simultanea por
 * HDMI, UART y TM1638; entrada por UART, joystick y TM1638.
 *
 * Con el monitor v3.2.0 o posterior (fat_readdir) muestra carpetas, entra y
 * sale de ellas y lista hasta 254 entradas por carpeta en paginas de 16. Con
 * un monitor anterior lista los 16 primeros archivos, como antes.
 *
 * Todo el video sale de la ROM del monitor (macros rom_vc_* de romapi.h).
 *
 * Mapa de memoria:
 *   $0200-$07FF  variables y stack del monitor (NO USAR)
 *   $0800-$7DFF  launcher (codigo, datos y BSS)
 *   $7E00-$7EFF  stack CC65 del launcher
 *   $7F00-$7FFF  cargador (loader.s)
 * ============================================================================
 */

#include <stdint.h>
#include "romapi.h"
#include "tm1638.h"
#include "joy.h"
#include "gfx.h"


/* ============================================================================
 * CONSTANTES
 * ============================================================================ */

#define MAX_READ            254     /* entradas que se leen (+ ".." = 255) */
#define OLD_MAX             16      /* mfs_list de los monitores anteriores */
#define PAGE_ROWS           16      /* filas de la lista en pantalla */
#define LOAD_ADDR           0x0800

/* Tamano maximo de una aplicacion: $0800-$7EFF (ver loader.s) */
#define MAX_SIZE            0x7700

#define SEP_EQ  "========================================"
#define SEP_DA  "----------------------------------------"

/* Brillo del TM1638 (0-7). LEFT alterna entre este valor y apagado. */
#define TM1638_BRIGHTNESS   5

/* Teclas del TM1638 */
#define TM_KEY_UP           1
#define TM_KEY_DOWN         2
#define TM_KEY_PGUP         3
#define TM_KEY_PGDN         4
#define TM_KEY_BACK         6
#define TM_KEY_QUIT         7
#define TM_KEY_SELECT       8

/* Paletas de fondo. La entrada 15 (paleta 3, color 3) es ademas BG_COLOR: en
 * la barra de seleccion sirve de tinta oscura sobre relleno claro. */
#define PAL_MUTED   0   /* panel / sombra / azul grisaceo */
#define PAL_ACCENT  1   /* panel / azul / hielo: logo, marcos y barras */
#define PAL_TEXT    2   /* panel / sombra / blanco */
#define PAL_SEL     3   /* ambar / ambar / BG_COLOR */

/* Paletas de sprite: 0 icono (se recarga segun el tipo), 3 estrellas y letra */
#define SPAL_ICON   0
#define SPAL_STAR   3

/* Flags de sprite */
#define SPR_BEHIND  0x20
#define SPR_2X      0x10

/* Reparto de la pantalla (filas 1-28 por el overscan) */
#define LOGO_COL    8
#define LOGO_ROW    2
#define SUB_ROW     6
#define PATH_ROW    7       /* carpeta actual */
#define PANEL_TOP   8
#define PANEL_BOT   25
#define LIST_L      1       /* panel de la lista: columnas 1-24 */
#define LIST_R      24
#define LIST_X      2
#define LIST_ROW    9
#define DET_L       26      /* panel de detalle: columnas 26-38 */
#define DET_R       38
#define DET_X       27
#define DET_W       11
#define LOAD_COL    2       /* barra de carga: igual que en loader.s */
#define LOAD_W      36
#define LOAD_ROW    26      /* tambien la primera fila de la ayuda */
#define HELP_ROW    27

/* Sprites */
#define SPR_LETTER  0
#define SPR_ICON    1       /* 1-4 */
#define SPR_STARS   5
#define NUM_STARS   14
#define ICON_X      244
#define ICON_Y      88

/* Filas del listado por UART (ventana con scroll) */
#define UART_LIST_ROWS  10

/* Acciones de entrada */
#define ACT_NONE    0
#define ACT_UP      1
#define ACT_DOWN    2
#define ACT_RUN     3
#define ACT_QUIT    4
#define ACT_PGUP    5
#define ACT_PGDN    6
#define ACT_BACK    7


/* ============================================================================
 * DATOS
 * ============================================================================ */

/* Mismo formato que rom_fat_dirent_t (fat_readdir escribe aqui directamente):
 * el byte reservado guarda el tipo FT_*. */
typedef struct {
    char     name[12];              /* terminado en 0 */
    uint16_t size;
    uint8_t  kind;                  /* FAT_TYPE_FILE / FAT_TYPE_DIR */
    uint8_t  type;                  /* FT_* */
} app_entry_t;

/* Tipos de archivo, por la extension. Solo los dos primeros se ejecutan. */
#define FT_BIN      0               /* .BIN */
#define FT_NOEXT    1               /* sin extension */
#define FT_TEXT     2               /* .TXT */
#define FT_DATA     3               /* .DAT */
#define FT_CONFIG   4               /* .INI .CFG */
#define FT_MUSIC    5               /* .SID */
#define FT_UNKNOWN  6
#define FT_DIR      7               /* carpeta */
#define FT_UP       8               /* ".." */
#define FT_RUNNABLE(t)  ((t) <= FT_NOEXT)
#define FT_FOLDER(t)    ((t) >= FT_DIR)

/* Extensiones reconocidas (3 letras cada una) y su tipo */
static const char ext_names[] = "BINTXTDATINICFGSID";
static const uint8_t ext_types[] = {
    FT_BIN, FT_TEXT, FT_DATA, FT_CONFIG, FT_CONFIG, FT_MUSIC
};

/* Por tipo: icono, colores (paleta de sprite 0) y nombre en el panel */
static const uint8_t ft_icon[] = {
    ICON_CHIP, ICON_CHIP, ICON_TEXT, ICON_DATA,
    ICON_CONFIG, ICON_MUSIC, ICON_UNKNOWN, ICON_FOLDER, ICON_FOLDER
};
static const uint16_t ft_pal[][4] = {
    { 0x000, 0x083, 0x052, 0x8FA },     /* verde   */
    { 0x000, 0xA25, 0x603, 0xFAC },     /* magenta */
    { 0x000, 0x25C, 0x138, 0xACF },     /* azul    */
    { 0x000, 0x25C, 0x138, 0xACF },     /* azul    */
    { 0x000, 0xC80, 0x730, 0xFE8 },     /* ambar   */
    { 0x000, 0xC80, 0x730, 0xFE8 },     /* ambar   */
    { 0x000, 0x89C, 0x459, 0xFFF },     /* gris    */
    { 0x000, 0xDB3, 0x962, 0xFE9 },     /* amarillo: carpeta */
    { 0x000, 0xDB3, 0x962, 0xFE9 }      /* amarillo: ".." */
};
static const char * const ft_name[] = {
    "PROGRAMA", "PROGRAMA", "TEXTO", "DATOS", "CONFIG", "MUSICA", "DESCONOCIDO",
    "CARPETA", "SUBIR"
};

/* Entradas de la carpeta, en el orden del disco; order[] las pone con las
 * carpetas primero. Con has_up, la entrada 0 es "..". */
static app_entry_t ents[MAX_READ];
static uint8_t  order[MAX_READ];
static app_entry_t up_entry = { "..", 0, FAT_TYPE_DIR, FT_UP };
static uint8_t  has_up;
static uint8_t  has_dirs;           /* monitor v3.2.0+: carpetas y fat_readdir */
static uint8_t  app_count;          /* entradas de la lista (con "..") */
static uint8_t  selected;
static uint8_t  scroll_offset;      /* solo para la UART */
static char     came_from[12];      /* carpeta de la que se sube con ".." */

static uint8_t  uart_lines_written;
static uint8_t  uart_header_done;

static uint8_t  joy_prev;
static uint8_t  tm_prev;
static uint8_t  display_on = 1;

static uint16_t star_x[NUM_STARS];
static uint8_t  frame;

static char     numbuf[6];

/* loader.s */
void loader_install(void);
void loader_clean(void);
void __fastcall__ loader_run(uint8_t pages);

static const uint16_t pal_init[32] = {
    0x000, 0x114, 0x002, 0x8AD,     /* 0 MUTED  */
    0x000, 0x114, 0x27E, 0xAEF,     /* 1 ACCENT */
    0x000, 0x114, 0x002, 0xFFF,     /* 2 TEXT   */
    0x000, 0xFB2, 0xFC3, 0x002,     /* 3 SEL (sin sombra); la 15 es BG_COLOR */
    0x000, 0x083, 0x052, 0x8FA,     /* sprites: icono (cambia con el tipo) */
    0x000, 0x000, 0x000, 0x000,     /*          libre      */
    0x000, 0x000, 0x000, 0x000,     /*          libre      */
    0x000, 0x459, 0x89C, 0xFFF      /*          estrellas y letra */
};

/* Latido del color de la barra de seleccion */
static const uint16_t sel_pulse[8] = {
    0xFB2, 0xFB3, 0xFC4, 0xFD5, 0xFD6, 0xFD5, 0xFC4, 0xFB3
};

/* Estrellas repartidas por toda la pantalla, sin alineaciones evidentes */
static const uint8_t star_y[NUM_STARS] = {
    12, 24, 33, 45, 53, 60, 18, 209, 216, 229, 40, 222, 8, 232
};


/* ============================================================================
 * UART
 * ============================================================================ */

/* Entrada i de la lista (0 = ".." si hay carpeta de arriba). */
static app_entry_t *entry(uint8_t i) {
    if (has_up) {
        if (i == 0) return &up_entry;
        i--;
    }
    return &ents[order[i]];
}

static void uart_print(const char *s) {
    while (*s) rom_uart_putc(*s++);
}

/* Convierte n a decimal en numbuf, alineado a la derecha en 'width' (1-5). */
static char *dec(uint16_t n, uint8_t width) {
    uint8_t i = width;

    numbuf[width] = '\0';
    do {
        numbuf[--i] = (char)('0' + (uint8_t)(n % 10));
        n /= 10;
    } while (n && i);
    while (i) numbuf[--i] = ' ';
    return numbuf;
}

static void uart_num(uint16_t n) {
    char *p = dec(n, 5);

    while (*p == ' ') p++;
    uart_print(p);
}

static void uart_clear_line(void) {
    uart_print("\x1B[K");
}

static void uart_put_line(const char *s) {
    uart_clear_line();
    uart_print(s);
    uart_print("\r\n");
}

/* Listado completo por UART. La cabecera se imprime una sola vez; despues se
 * sube el cursor y se reescriben solo las filas. */
static void uart_show_list(void) {
    uint8_t i;
    uint8_t n;
    uint8_t idx;
    uint8_t len;
    app_entry_t *e;

    if (selected < scroll_offset) {
        scroll_offset = selected;
    } else if (selected >= scroll_offset + UART_LIST_ROWS) {
        scroll_offset = selected - (UART_LIST_ROWS - 1);
    }

    if (!uart_header_done) {
        uart_put_line(SEP_EQ);
        uart_put_line("  APP LAUNCHER - Monitor 6502");
        uart_put_line(SEP_EQ);
        uart_put_line("  W/S=Mover  A/D=Pagina  ENTER=Abrir");
        uart_put_line(has_dirs ? "  BS=Atras  Q=Salir" : "  Q=Salir");
        if (has_dirs) {
            uart_clear_line();
            uart_print("  Carpeta: ");
            uart_put_line(rom_fat_cwd());
        }
        uart_put_line(SEP_DA);
        uart_header_done = 1;
    } else if (uart_lines_written) {
        uart_print("\x1B[");
        uart_num(uart_lines_written);
        rom_uart_putc('A');
    }

    n = app_count - scroll_offset;
    if (n > UART_LIST_ROWS) n = UART_LIST_ROWS;

    for (i = 0; i < n; i++) {
        idx = scroll_offset + i;
        e = entry(idx);
        uart_clear_line();
        uart_print(idx == selected ? " > " : "   ");
        uart_print(dec(idx + 1, 3));
        uart_print(": ");
        uart_print(e->name);
        for (len = 0; e->name[len]; len++) ;
        for (; len < 12; len++) rom_uart_putc(' ');
        if (FT_FOLDER(e->type)) {
            uart_print(" <DIR>\r\n");
        } else {
            uart_print(" (");
            uart_num(e->size);
            uart_print(" bytes)\r\n");
        }
    }

    uart_put_line(SEP_DA);
    uart_clear_line();
    uart_print("  Item ");
    uart_num(selected + 1);
    rom_uart_putc('/');
    uart_num(app_count);
    uart_print("\r\n");
    uart_lines_written = n + 2;
}


/* ============================================================================
 * PANTALLA
 * ============================================================================ */

/* Las macros rom_vc_* se expanden en cada uso: las que mas se repiten van en
 * una funcion para ahorrar espacio. */
static void cell(uint8_t col, uint8_t row, uint8_t tile, uint8_t pal) {
    rom_vc_put_cell(col, row, tile);
    rom_vc_put_attr(col, row, pal);
}

static void label(uint8_t col, uint8_t row, const char *s, uint8_t pal) {
    rom_vc_put_str_pal(col, row, s, pal);
}

static void sprite(uint8_t spr, uint16_t x, uint8_t y, uint8_t flags) {
    rom_vc_sprite_move(spr, x, y, flags);
}

static void sprite_tile(uint8_t spr, uint8_t tile) {
    rom_vc_oam_put(spr, 2, tile);
}

/* Texto con fondo opaco (fuente propia), rellenado hasta 'width'. La fuente
 * propia solo tiene $20-$5F: las minusculas se pasan a mayusculas. */
static void text(uint8_t col, uint8_t row, const char *s, uint8_t width,
                 uint8_t pal) {
    uint8_t c;

    while (width) {
        c = ' ';
        if (*s) {
            c = (uint8_t)*s++;
            if (c >= 'a' && c <= 'z') c -= 32;
            if (c < 0x20 || c > 0x5F) c = '?';
        }
        cell(col, row, T_OPAQUE(c), pal);
        col++;
        width--;
    }
}

static void text_center(uint8_t row, const char *s, uint8_t pal) {
    uint8_t len = 0;
    uint8_t pad;

    while (s[len] && len < DET_W) len++;
    pad = (DET_W - len) >> 1;
    text(DET_X, row, "", pad, pal);
    text(DET_X + pad, row, s, DET_W - pad, pal);
}

/* Barra de 'width' celdas; 'level' en cuartos de celda. */
static void draw_bar(uint8_t col, uint8_t row, uint8_t width, uint8_t level) {
    uint8_t n;

    while (width) {
        n = level > 4 ? 4 : level;
        cell(col, row, T_BAR + n, PAL_ACCENT);
        level -= n;
        col++;
        width--;
    }
}

static void draw_panel(uint8_t l, uint8_t r) {
    uint8_t x;
    uint8_t y;

    cell(l, PANEL_TOP, T_FR_TL, PAL_ACCENT);
    cell(r, PANEL_TOP, T_FR_TR, PAL_ACCENT);
    cell(l, PANEL_BOT, T_FR_BL, PAL_ACCENT);
    cell(r, PANEL_BOT, T_FR_BR, PAL_ACCENT);
    for (x = l + 1; x < r; x++) {
        cell(x, PANEL_TOP, T_FR_T, PAL_ACCENT);
        cell(x, PANEL_BOT, T_FR_B, PAL_ACCENT);
    }
    for (y = PANEL_TOP + 1; y < PANEL_BOT; y++) {
        cell(l, y, T_FR_L, PAL_ACCENT);
        text(l + 1, y, "", r - l - 1, PAL_TEXT);
        cell(r, y, T_FR_R, PAL_ACCENT);
    }
}

/* Limpia las filas de abajo y pone la ayuda (filas 26-28). */
static void draw_help(void) {
    uint8_t x;

    for (x = 0; x < 40; x++) {
        cell(x, LOAD_ROW, T_BLANK, PAL_MUTED);
        cell(x, HELP_ROW, T_BLANK, PAL_MUTED);
        cell(x, HELP_ROW + 1, T_BLANK, PAL_MUTED);
    }
    label(2, LOAD_ROW, "W/S K1/K2 JOY", PAL_ACCENT);
    label(16, LOAD_ROW, "mover", PAL_MUTED);
    label(23, LOAD_ROW, "A/D K3/K4", PAL_ACCENT);
    label(33, LOAD_ROW, "pagina", PAL_MUTED);
    label(2, HELP_ROW, "ENTER K8 FIRE", PAL_ACCENT);
    label(16, HELP_ROW, "abrir", PAL_MUTED);
    if (has_dirs) {
        label(23, HELP_ROW, "BS K6", PAL_ACCENT);
        label(29, HELP_ROW, "atras", PAL_MUTED);
    }
    label(2, HELP_ROW + 1, "Q K7", PAL_ACCENT);
    label(7, HELP_ROW + 1, "salir", PAL_MUTED);
    label(23, HELP_ROW + 1, "JOY DER", PAL_ACCENT);
    label(31, HELP_ROW + 1, "pag +", PAL_MUTED);
}

/* Carpeta actual, encima de la lista (solo con monitor v3.2.0+). */
static void draw_path(void) {
    uint8_t x;

    for (x = 0; x < 40; x++) cell(x, PATH_ROW, T_BLANK, PAL_MUTED);
    if (has_dirs) label(LIST_L, PATH_ROW, rom_fat_cwd(), PAL_MUTED);
}

/* Mensaje en la fila de la ayuda. */
static void message(const char *s, uint8_t pal) {
    uint8_t x;

    for (x = 0; x < 40; x++) {
        cell(x, HELP_ROW, T_BLANK, pal);
        cell(x, HELP_ROW + 1, T_BLANK, pal);
    }
    label(LOAD_COL, HELP_ROW + 1, s, pal);
}

/* Fila de pantalla de la entrada i (dentro de su pagina). Con 8 entradas o
 * menos se deja una fila libre entre ellas. */
static uint8_t row_of(uint8_t i) {
    i &= PAGE_ROWS - 1;
    return LIST_ROW + (app_count > 8 ? i : i << 1);
}

static void draw_row(uint8_t i) {
    uint8_t row = row_of(i);
    uint8_t sel = (i == selected);
    uint8_t pal = sel ? PAL_SEL : PAL_TEXT;
    uint8_t dim = sel ? PAL_SEL : PAL_MUTED;
    app_entry_t *e = entry(i);

    text(LIST_X, row, sel ? ">" : "", 1, pal);
    text(LIST_X + 1, row, dec(i + 1, 3), 4, dim);
    text(LIST_X + 5, row, e->name, 12, pal);
    text(LIST_X + 17, row, FT_FOLDER(e->type) ? "<DIR>" : dec(e->size, 5), 5, dim);
}

/* La pagina de la entrada seleccionada; las filas sobrantes, en blanco. */
static void draw_list(void) {
    uint8_t first = selected & (uint8_t)~(PAGE_ROWS - 1);
    uint8_t r;

    for (r = 0; r < PAGE_ROWS; r++) {
        if (first + r < app_count) {
            draw_row(first + r);
        } else if (app_count > 8) {
            text(LIST_X, LIST_ROW + r, "", LIST_R - LIST_X, PAL_TEXT);
        }
    }
}

static void hex16(char *p, uint16_t n) {
    uint8_t i = 4;
    uint8_t d;

    while (i) {
        d = (uint8_t)n & 0x0F;
        p[--i] = (char)(d < 10 ? '0' + d : 'A' - 10 + d);
        n >>= 4;
    }
}

/* Icono del tipo de archivo y su letra: la inicial en blanco sobre el chip,
 * un '?' oscuro sobre la hoja en blanco y nada sobre los demas. */
static void draw_icon(uint8_t type, char first) {
    static const uint8_t none[8] = { 0 };
    uint8_t icon = ft_icon[type];
    uint16_t off = (uint16_t)icon << 5;
    const uint8_t *g;
    uint8_t c;
    uint8_t i;

    for (i = 0; i < 4; i++) {
        rom_vc_load_spr_pattern(SP_ICON + i, gfx_icon0 + off, gfx_icon1 + off);
        off += 8;
    }
    rom_vc_pal_load_spr(SPAL_ICON, ft_pal[type]);

    if (icon == ICON_CHIP) {
        c = (uint8_t)first;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 0x20 || c > 0x5F) c = '?';
        g = gfx_font + ((uint16_t)(uint8_t)(c - 0x20) << 3);
        rom_vc_load_spr_pattern(SP_LETTER, g, g);              /* color 3 */
    } else if (icon == ICON_UNKNOWN) {
        g = gfx_font + (('?' - 0x20) << 3);
        rom_vc_load_spr_pattern(SP_LETTER, g, none);           /* color 1 */
    } else {
        rom_vc_load_spr_pattern(SP_LETTER, none, none);
    }
}

static void draw_detail(void) {
    app_entry_t *a = entry(selected);
    char range[12];
    uint8_t c;

    text_center(16, a->name, PAL_TEXT);
    draw_icon(a->type, a->name[0]);

    if (FT_FOLDER(a->type)) {
        text(DET_X, 18, ft_name[a->type], DET_W, PAL_TEXT);
        text(DET_X, 20, "", DET_W, PAL_TEXT);
        text(DET_X, 22, a->type == FT_UP ? "VOLVER" : "ENTRAR", DET_W, PAL_SEL);
        text(DET_X, 23, "", DET_W, PAL_TEXT);
        goto counter;
    }

    text(DET_X, 18, "BYTES", 6, PAL_MUTED);
    text(DET_X + 6, 18, dec(a->size, 5), 5, PAL_TEXT);

    if (!FT_RUNNABLE(a->type)) {
        text(DET_X, 20, ft_name[a->type], DET_W, PAL_TEXT);
        text(DET_X, 22, "NO ES APP", DET_W, PAL_SEL);
        text(DET_X, 23, "", DET_W, PAL_TEXT);
        goto counter;
    }

    range[0] = '$';
    hex16(range + 1, LOAD_ADDR);
    range[5] = '-';
    range[6] = '$';
    hex16(range + 7, LOAD_ADDR - 1 + a->size);
    range[11] = '\0';
    text(DET_X, 20, range, DET_W, PAL_TEXT);

    /* La barra mide la ocupacion de la RAM disponible (44 cuartos de celda).
     * Se divide por 256 para no salir de 16 bits. */
    if (a->size > MAX_SIZE) {
        text(DET_X, 22, "NO CABE", DET_W, PAL_SEL);
        c = 44;
    } else {
        text(DET_X, 22, "RAM", 7, PAL_MUTED);
        c = (uint8_t)(((a->size >> 8) * 100) / (MAX_SIZE >> 8));
        text(DET_X + 7, 22, dec(c, 3), 3, PAL_TEXT);
        text(DET_X + 10, 22, "%", 1, PAL_TEXT);
        c = (uint8_t)(((a->size >> 8) * 44) / (MAX_SIZE >> 8));
        if (c == 0) c = 1;
    }
    draw_bar(DET_X, 23, DET_W, c);

counter:
    text(DET_X, 9, "N", 2, PAL_MUTED);
    text(DET_X + 2, 9, dec(selected + 1, 3), 3, PAL_TEXT);
    text(DET_X + 5, 9, "/", 1, PAL_MUTED);
    text(DET_X + 6, 9, dec(app_count, 3), 5, PAL_MUTED);
    text(DET_X, 24, "PAG", 4, PAL_MUTED);
    text(DET_X + 4, 24, dec((selected >> 4) + 1, 2), 2, PAL_TEXT);
    text(DET_X + 6, 24, "/", 1, PAL_MUTED);
    text(DET_X + 7, 24, dec((uint8_t)((app_count + PAGE_ROWS - 1) >> 4), 2), 4,
         PAL_MUTED);
}

static void place_icon(void) {
    uint8_t y = ICON_Y + ((frame >> 5) & 1);
    uint8_t flags = SPR_2X | SPAL_ICON;

    sprite(SPR_LETTER, ICON_X + 8, y + 9, SPR_2X | SPAL_STAR);
    sprite(SPR_ICON, ICON_X, y, flags);
    sprite(SPR_ICON + 1, ICON_X + 16, y, flags);
    sprite(SPR_ICON + 2, ICON_X, y + 16, flags);
    sprite(SPR_ICON + 3, ICON_X + 16, y + 16, flags);
}

/* Carga patrones y paletas. Se hace con la pantalla vacia. */
static void video_init(void) {
    uint8_t c;
    uint8_t i;
    uint8_t bits;
    uint8_t prev;
    uint8_t shadow;
    uint8_t p0[8];
    uint8_t p1[8];
    const uint8_t *g;

    rom_vc_wait_ready();
    rom_vc_set_font_color(3);
    rom_vc_clear_vram();            /* limpia, repone la fuente, apaga sprites */
    rom_vc_fill_tilemap(T_BLANK);
    rom_vc_set_raster(0xFF, 0xFF);
    rom_vc_set_scroll_x(0);
    rom_vc_set_scroll_y(0);
    rom_vc_wait_vblank();
    rom_vc_pal_load(0, pal_init, 32);

    /* Fuente opaca: fondo color 1, sombra color 2, tinta color 3 */
    g = gfx_font;
    for (c = T_OPAQUE(0x20); c != T_OPAQUE(0x60); c++) {
        prev = 0;
        for (i = 0; i < 8; i++) {
            bits = *g++;
            shadow = (prev >> 1) & (uint8_t)~bits;
            p0[i] = (uint8_t)~shadow;
            p1[i] = bits | shadow;
            prev = bits;
        }
        rom_vc_load_bg_pattern(c, p0, p1);
    }

    /* Logo: degradado vertical color 3 -> trama -> color 2 */
    g = gfx_logo;
    for (c = 0; c < 72; c++) {
        for (i = 0; i < 8; i++) {
            bits = *g++;
            p1[i] = bits;
            p0[i] = c < 24 ? bits : 0;
            if (c >= 24 && c < 48 && i < 4) p0[i] = bits & (i & 1 ? 0x55 : 0xAA);
        }
        rom_vc_load_bg_pattern((uint8_t)(T_LOGO + c), p0, p1);
    }
    rom_vc_load_tiles(T_UI, UI_TILES, gfx_ui0, gfx_ui1);
    for (i = 0; i < SP_COUNT; i++) {
        rom_vc_load_spr_pattern(i, gfx_spr0 + (i << 3), gfx_spr1 + (i << 3));
    }
}

/* Cabecera y estrellas, comunes al menu y a la pantalla de error. */
static void draw_header(void) {
    uint8_t x;
    uint8_t y;
    uint8_t t = T_LOGO;

    for (y = LOGO_ROW; y < LOGO_ROW + 3; y++) {
        for (x = LOGO_COL; x < LOGO_COL + 24; x++) {
            cell(x, y, t, PAL_ACCENT);
            t++;
        }
    }
    label(6, SUB_ROW, "MONITOR 6502", PAL_TEXT);
    label(20, SUB_ROW, "TANG NANO 9K", PAL_MUTED);

    for (x = 0; x < NUM_STARS; x++) {
        star_x[x] = (uint16_t)x * 97 % 320;
        sprite_tile(SPR_STARS + x, x % 3 == 2 ? SP_STAR2 : SP_STAR);
        sprite(SPR_STARS + x, star_x[x], star_y[x],
                           SPR_BEHIND | SPAL_STAR);
    }
}

static void draw_menu(void) {
    uint8_t i;

    draw_path();
    draw_panel(LIST_L, LIST_R);
    draw_panel(DET_L, DET_R);
    draw_list();
    draw_detail();
    draw_help();

    sprite_tile(SPR_LETTER, SP_LETTER);
    for (i = 0; i < 4; i++) sprite_tile(SPR_ICON + i, SP_ICON + i);
    place_icon();
}

/* Un paso de animacion; se llama al entrar en VBLANK. */
static void animate(void) {
    uint8_t i;
    uint16_t x;

    /* Media docena de estrellas por frame; las grandes van mas rapido */
    for (i = frame & 1; i < NUM_STARS; i += 2) {
        x = star_x[i] + 1 + (i % 3);
        if (x >= 320) x = 0;
        star_x[i] = x;
        sprite(SPR_STARS + i, x, star_y[i], SPR_BEHIND | SPAL_STAR);
    }
    if (app_count) {
        if ((frame & 7) == 0) {
            rom_vc_pal_set_bg(PAL_SEL, 1, sel_pulse[(frame >> 3) & 7]);
        }
        if ((frame & 31) == 0) place_icon();
    }
    frame++;
}


/* ============================================================================
 * TM1638
 * ============================================================================ */

static void tm1638_show_filename(const char *name) {
    char buf[9];
    uint8_t i;

    for (i = 0; i < 8; i++) buf[i] = *name ? *name++ : ' ';
    buf[8] = '\0';
    tm1638_show_text(buf);
}


/* ============================================================================
 * SD Y EJECUCION
 * ============================================================================ */

/* Tipo por la extension (nombres 8.3, sin distinguir mayusculas). */
static uint8_t file_type(const char *name) {
    const char *dot = 0;
    const char *e;
    char c;
    uint8_t i;
    uint8_t k;

    for (; *name; name++) {
        if (*name == '.') dot = name;
    }
    if (!dot) return FT_NOEXT;
    if (name - dot != 4) return FT_UNKNOWN;     /* extension de 3 letras */

    for (i = 0; i < sizeof(ext_types); i++) {
        e = ext_names + i * 3;
        for (k = 0; k < 3; k++) {
            c = dot[1 + k];
            if (c >= 'a' && c <= 'z') c -= 32;
            if (c != e[k]) break;
        }
        if (k == 3) return ext_types[i];
    }
    return FT_UNKNOWN;
}

/* Monta la SD. 0 si va bien. */
static uint8_t mount_sd(void) {
    uint8_t r = rom_sd_init();

    if (r == SD_OK) r = rom_mfs_mount();
    if (r != MFS_OK) {
        uart_print("ERROR: SD (");
        uart_num(r);
        uart_print(")\r\n");
    }
    return r;
}

/* Lee la carpeta actual: carpetas primero, luego archivos (sin los vacios).
 * Con un monitor anterior a v3.2.0, los 16 archivos de mfs_list. */
static void scan_dir(void) {
    rom_mfs_fileinfo_t info;
    uint8_t n;
    uint8_t i;
    uint8_t j;
    uint8_t pass;
    uint8_t cnt = 0;
    app_entry_t *e;

    if (has_dirs) {
        n = rom_fat_readdir_via_zp(ents, 0, MAX_READ);
        has_up = rom_fat_cwd()[1] != '\0';
    } else {
        n = 0;
        for (i = 0; i < OLD_MAX; i++) {
            if (rom_mfs_list_via_zp(i, &info) != MFS_OK) continue;
            e = &ents[n++];
            for (j = 0; j < 12; j++) e->name[j] = info.name[j];
            e->name[11] = '\0';
            e->size = info.size;
            e->kind = FAT_TYPE_FILE;
        }
    }

    for (pass = FAT_TYPE_DIR; pass != 0xFF; pass--) {
        for (i = 0; i < n; i++) {
            e = &ents[i];
            if (e->kind != pass) continue;
            if (pass == FAT_TYPE_DIR) {
                e->type = FT_DIR;
            } else {
                if (e->size == 0) continue;
                e->type = file_type(e->name);
            }
            order[cnt++] = i;
        }
    }
    app_count = cnt + has_up;
    selected = 0;
    scroll_offset = 0;
}

/* Vuelve al monitor sin que relance BOOT.INI (flag $C004). */
static void quit_to_monitor(void) {
    tm1638_clear_display();
    loader_clean();
    uart_print("\r\nVolviendo al monitor...\r\n");
    rom_delay_ms(200);
    SYSFLAGS = SYSFLAG_NOBOOT;
    ((void (*)(void))0x8000)();
}

/* Solo retorna si hay un error. */
static void launch_app(void) {
    app_entry_t *a = entry(selected);
    const char *err;

    if (!FT_RUNNABLE(a->type)) {
        uart_print("\r\n  ");
        uart_print(a->name);
        uart_print(": ");
        err = "NO EJECUTABLE";
        goto fail;
    }

    uart_print("\r\n  Cargando ");
    uart_print(a->name);
    uart_print(" en $0800...\r\n");

    if (a->size > MAX_SIZE) {
        err = "ERROR: no cabe en memoria";
    } else if (rom_mfs_open(a->name) == MFS_OK) {
        tm1638_clear_display();
        message("Cargando", PAL_TEXT);
        label(LOAD_COL + 9, HELP_ROW + 1, a->name, PAL_ACCENT);

        /* La UART debe vaciarse antes de que nos sobrescriban */
        while (!rom_uart_tx_ready()) { }
        rom_delay_ms(20);

        draw_bar(LOAD_COL, LOAD_ROW, LOAD_W, 0);
        loader_run((uint8_t)((a->size + 255) >> 8));    /* no retorna */
    } else {
        err = "ERROR: no se pudo abrir";
    }

    uart_print("  ");
fail:
    uart_print(err);
    uart_print("\r\n");
    message(err, PAL_ACCENT);
    tm1638_show_text("ERROR   ");
    rom_delay_ms(2000);
    draw_help();
    uart_header_done = 0;
    uart_lines_written = 0;
}


/* ============================================================================
 * ENTRADA
 * ============================================================================ */

static uint8_t read_uart(void) {
    if (!rom_uart_rx_ready()) return ACT_NONE;
    switch (rom_uart_getc()) {
        case 'w': case 'W': case '8': return ACT_UP;
        case 's': case 'S': case '2': return ACT_DOWN;
        case 'a': case 'A': case '4': return ACT_PGUP;
        case 'd': case 'D': case '6': return ACT_PGDN;
        case 0x08: case 0x7F:         return ACT_BACK;
        case 'q': case 'Q':           return ACT_QUIT;
        case 0x0D:                    return ACT_RUN;
    }
    return ACT_NONE;
}

static uint8_t read_joy(void) {
    uint8_t j;
    uint8_t edge;

    /* El TM1638 reescribe $C002 en cada operacion: reconfigurar siempre */
    joy_init();
    j = joy_read();
    edge = j & (uint8_t)~joy_prev;
    joy_prev = j;

    /* LEFT enciende/apaga el TM1638 (elimina su ruido en el audio) */
    if (edge & JOY_A_LEFT) {
        if (display_on) {
            tm1638_display_off();
            display_on = 0;
        } else {
            tm1638_display_on();
            display_on = 1;
            if (app_count) tm1638_show_filename(entry(selected)->name);
        }
    }
    if (edge & JOY_A_UP)    return ACT_UP;
    if (edge & JOY_A_DOWN)  return ACT_DOWN;
    if (edge & JOY_A_RIGHT) return ACT_PGDN;
    if (edge & JOY_A_FIRE)  return ACT_RUN;
    return ACT_NONE;
}

static uint8_t read_tm(void) {
    uint8_t key = tm1638_get_key_pressed();

    if (key == tm_prev) return ACT_NONE;
    tm_prev = key;
    switch (key) {
        case TM_KEY_UP:     return ACT_UP;
        case TM_KEY_DOWN:   return ACT_DOWN;
        case TM_KEY_PGUP:   return ACT_PGUP;
        case TM_KEY_PGDN:   return ACT_PGDN;
        case TM_KEY_BACK:   return ACT_BACK;
        case TM_KEY_SELECT: return ACT_RUN;
        case TM_KEY_QUIT:   return ACT_QUIT;
    }
    return ACT_NONE;
}

static void move_to(uint8_t n) {
    uint8_t old = selected;

    selected = n;
    if ((old ^ n) & (uint8_t)~(PAGE_ROWS - 1)) {
        draw_list();                /* otra pagina */
    } else {
        draw_row(old);
        draw_row(n);
    }
    draw_detail();
    place_icon();
    uart_show_list();
    tm1638_show_filename(entry(n)->name);
}

static uint8_t same_name(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* Pantalla y UART de la carpeta recien leida. */
static void show_dir(void) {
    if (app_count == 0) {
        draw_path();
        draw_panel(LIST_L, LIST_R);
        draw_panel(DET_L, DET_R);
        label(4, 13, "NO HAY APLICACIONES", PAL_ACCENT);
        label(3, 16, "Revisa la SD (FAT16/FAT32)", PAL_TEXT);
        label(4, 18, "y pulsa RESET o Q / K7", PAL_MUTED);
        draw_help();
        uart_print("\r\n  NO HAY APLICACIONES. Revisa la SD (FAT16/FAT32).\r\n"
                   "  RESET para reintentar, Q para salir.\r\n");
        tm1638_show_text("NO  FILE");
        return;
    }
    draw_menu();
    uart_header_done = 0;
    uart_lines_written = 0;
    uart_print("\r\n");
    uart_show_list();
    tm1638_show_filename(entry(selected)->name);
}

/* Entra en la carpeta 'name' ("..": la de arriba, y queda seleccionada la
 * carpeta de la que se viene). */
static void open_dir(const char *name) {
    const char *p;
    const char *last;
    uint8_t i;
    uint8_t up = (name[0] == '.');

    came_from[0] = '\0';
    if (up) {
        last = p = rom_fat_cwd();
        for (; *p; p++) {
            if (*p == '/') last = p + 1;
        }
        for (i = 0; i < 11 && last[i]; i++) came_from[i] = last[i];
        came_from[i] = '\0';
    }
    if (rom_fat_cd(name) != MFS_OK) {
        message("NO SE PUDO ABRIR LA CARPETA", PAL_ACCENT);
        rom_delay_ms(1500);
        draw_help();
        return;
    }
    scan_dir();
    if (up) {
        for (i = 0; i < app_count; i++) {
            if (entry(i)->type == FT_DIR && same_name(entry(i)->name, came_from)) {
                selected = i;
                break;
            }
        }
    }
    show_dir();
}


/* ============================================================================
 * MAIN
 * ============================================================================ */

int main(void) {
    uint8_t act;

    if (!rom_vc_present()) {
        uart_print("\r\nEl launcher necesita el monitor v2.9.0 o posterior\r\n");
        SYSFLAGS = SYSFLAG_NOBOOT;
        return 0;                   /* startup.s vuelve al monitor */
    }

    loader_install();

    video_init();
    draw_header();

    tm1638_init();
    tm1638_set_brightness(TM1638_BRIGHTNESS);
    tm1638_show_text(" LAUNCH ");
    joy_init();
    joy_prev = joy_read();          /* un FIRE ya pulsado no lanza nada */

    has_dirs = rom_has_readdir();
    app_count = 0;
    if (mount_sd() == MFS_OK) scan_dir();
    show_dir();

    while (1) {
        rom_vc_wait_vblank_end();
        rom_vc_wait_vblank();
        animate();

        act = read_uart();
        if (act == ACT_NONE) {
            /* Joystick y TM1638 cada 3 frames (50 ms): hace de antirrebote */
            if (frame % 3 == 0) {
                act = read_joy();
                if (act == ACT_NONE) act = read_tm();
            }
        }

        if (act == ACT_QUIT) quit_to_monitor();
        if (app_count == 0) continue;

        if (act == ACT_UP && selected > 0) {
            move_to(selected - 1);
        } else if (act == ACT_DOWN && selected < app_count - 1) {
            move_to(selected + 1);
        } else if (act == ACT_PGUP && selected > 0) {
            move_to(selected >= PAGE_ROWS ? selected - PAGE_ROWS : 0);
        } else if (act == ACT_PGDN && app_count > PAGE_ROWS) {
            /* pagina siguiente; desde la ultima, vuelve a la primera */
            if ((selected | (PAGE_ROWS - 1)) >= app_count - 1) {
                move_to(0);
            } else if (selected + PAGE_ROWS < app_count) {
                move_to(selected + PAGE_ROWS);
            } else {
                move_to(app_count - 1);
            }
        } else if (act == ACT_BACK && has_up) {
            open_dir("..");
        } else if (act == ACT_RUN) {
            if (entry(selected)->type == FT_UP) {
                open_dir("..");
            } else if (entry(selected)->type == FT_DIR) {
                open_dir(entry(selected)->name);
            } else {
                launch_app();
                uart_show_list();
                tm1638_show_filename(entry(selected)->name);
            }
        }
    }
}
