/**
 * ROMAPI.H - Header para acceder a la ROM API del Monitor 6502
 * 
 * La ROM expone una Jump Table fija en $BF00 con funciones del sistema.
 * Los programas standalone pueden llamar estas funciones sin incluir
 * las librerias, ahorrando espacio en RAM.
 * 
 * JUMP TABLE: $BF00 - $BF86 (45 funciones) y $BF8E - $BF9F (6, carpetas)
 * MAGIC:      $BF87 - "ROMAPI" + version (7 bytes; $31 = v3.1.0, $32 = v3.2.0)
 * VIDEO:      $BE40 - "VC" + tabla de 50 funciones (v2.8.0+, ver seccion 4)
 * 
 * 
 *   CONVENCIN DE LLAMADA (CC65):                         
 *   - Fastcall: parametros en A/X (funciona desde afuera) 
 *   - Stack: parametros por stack software CC65           
 *   - [ZP]: parametros en Zero Page fijo ($F0-$F7)        
 *     Los wrappers ZP evitan conflictos de stack entre     
 *     el monitor ($000E) y programas externos ($0026).     
 * 
 * 
 * ===========================================================================
 * TABLA RPIDA
 * ===========================================================================
 * 
 * Address   Funcion            Conv.    Parametros ZP (si aplica)
 * -------   ------------------ -------- -------------------------------
 * $BF00     sd_init()          fastcall
 * $BF03     mfs_mount()        fastcall
 * $BF06     mfs_open(name)     fastcall  name en AX
 * $BF09     mfs_read           [ZP]      $F0=buf, $F2=len
 * $BF0C     mfs_close()        fastcall
 * $BF0F     mfs_get_size()     fastcall
 * $BF12     mfs_list           [ZP]      $F4=index, $F5=info ptr
 * $BF15     uart_init()        fastcall
 * $BF18     uart_putc(c)       fastcall  c en A
 * $BF1B     uart_getc()        fastcall  retorna en A
 * $BF1E     uart_puts(str)     fastcall  str en AX  [ZP] ptr1, destruye Y
 * $BF21     uart_rx_ready()    fastcall  retorna status en A
 * $BF24     uart_tx_ready()    fastcall  retorna status en A
 * $BF27     mfs_read_ext       [ZP]      $F0=buf, $F2=len
 * $BF2A     xmodem_receive     fastcall  dest addr en AX
 * $BF2D     get_micros()       fastcall  retorna uint32
 * $BF30     delay_us(us)       fastcall  us en AX
 * $BF33     delay_ms(ms)       fastcall  ms en AX
 * $BF36     uart_clear_errors  fastcall
 * $BF39     uart_set_baudrate  fastcall  divisor en AX
 * $BF3C     mfs_create         [ZP]      $F4=name, $F6=size
 * $BF3F     mfs_write          [ZP]      $F4=buf, $F6=len
 * $BF42     mfs_delete(name)   fastcall  name en AX
 * $BF45     mfs_format()       fastcall
 * $BF48     spi_init()         fastcall
 * $BF4B     spi_select(cs)     fastcall  cs en A
 * $BF4E     spi_deselect()     fastcall
 * $BF51     spi_transfer(d)    fastcall  d en A, retorna en A
 * $BF54     spi_send(d)        fastcall  d en A
 * $BF57     spi_receive()      fastcall  retorna en A
 * $BF5A     spi_busy()         fastcall  retorna status en A
 * $BF5D     i2c_init()         fastcall
 * $BF60     i2c_start(dev,rw)  stack     rw en A, dev en stack (ver nota abajo)
 * $BF63     i2c_stop()         fastcall
 * $BF66     i2c_write_byte(d)  fastcall  d en A, retorna ACK
 * $BF69     i2c_read_byte(a)   fastcall  ack en A, retorna byte
 * $BF6C     i2c_write          stack     (ver nota abajo)
 * $BF6F     i2c_read           stack     (ver nota abajo)
 * $BF72     sd_read_sector     [ZP]      $F0=sector(32b), $F4=buf
 * $BF75     sd_write_sector    [ZP]      $F0=sector(32b), $F4=buf
 * $BF78     sd_is_ready()      fastcall
 * $BF7B     sd_get_type()      fastcall
 * $BF7E     mfs_load_file      [ZP]      $F4=name, $F6=addr
 * $BF81     mfs_load_run       [ZP]      $F4=name, $F6=addr
 * $BF84     mfs_seek(offset)   fastcall  offset en AX
 * $BF87     Magic "ROMAPI"     -         Identificador + version
 * $BF8E     fat_cd(path)       fastcall  path en AX ("/", "..", "A/B")
 * $BF91     fat_mkdir(name)    fastcall  name en AX
 * $BF94     fat_rmdir(name)    fastcall  name en AX (carpeta vacia)
 * $BF97     fat_cwd()          fastcall  retorna puntero a la ruta en AX
 * $BF9A     fat_dirlist        [ZP]      $F4=index, $F5=info ptr
 * $BF9D     fat_readdir        [ZP]      $F0=buf, $F2=primera, $F4=max (v3.2.0)
 *
 * NOTA: las carpetas ($BF8E-$BF9A) existen desde v3.1.0: comprobar que el
 *       byte de version ($BF8D) es $31 o mayor antes de llamarlas;
 *       fat_readdir ($BF9D) existe desde v3.2.0 (byte de version $32).
 * NOTA: i2c_start ($BF60), i2c_write ($BF6C) e i2c_read ($BF6F) leen
 *       parametros del stack CC65 del MONITOR (puntero en $0E) y no tienen
 *       wrapper ZP: no funcionan desde un programa con su propio stack, ni
 *       con la macro rom_i2c_start. Usar los registros $C010-$C014 o enlazar
 *       i2c-6502-cc65. Ademas, i2c_write e i2c_read escriben en $20-$21.
 * NOTA: mfs_list ($BF12) devuelve 15 bytes $EA en monitores anteriores a
 *       v2.8.0.
 * NOTA: sd_read_sector ($BF72) y sd_write_sector ($BF75) intercambiaban
 *       las dos mitades del sector antes de v2.9.1 (sector 5 -> 327680).
 *
 * ===========================================================================
 * PRESERVACION DE REGISTROS
 * ===========================================================================
 *
 * Ninguna entrada de la jump table guarda y restaura los registros del
 * llamante. Se comportan como funciones CC65 normales ("fastcall"):
 *
 *   A, X  -> SON DE RETORNO. Se destruyen siempre. Nunca asumir que
 *            conservan su valor tras la llamada.
 *   Y     -> NO esta garantizado. uart_puts lo usa como indice y termina
 *            con Y = longitud de la cadena. Guardar antes si se necesita.
 *   P     -> puede cambiar (las rutinas lo consultan con AND/BEQ).
 *
 * ZERO PAGE: las rutinas del monitor usan la zero page del runtime CC65
 * (ptr1 = $16, ptr2 = $18, tmp1 = $1E, sreg = $10...). En concreto:
 *
 *   uart_puts ($BF1E) escribe ptr1 y ptr1+1.  <- CUIDADO
 *   mfs_read ($BF09), mfs_read_ext ($BF27) usan $F0-$F3; fat_readdir
 *   ($BF9D) usa $F0-$F4 y fat_dirlist ($BF9A) $F4-$F6.
 *   mfs_list ($BF12), mfs_create ($BF3C), mfs_write ($BF3F),
 *   mfs_load_file ($BF7E), mfs_load_run ($BF81),
 *   sd_read_sector ($BF72), sd_write_sector ($BF75)
 *   usan $F4-$F7.
 *
 * CONSECUENCIA PRACTICA: no interrumpir una expresion C que este usando
 * un puntero y llamar a la ROM API en medio. Con CC65 lo normal es seguro
 * porque cada funcion se evalua por separado:
 *
 *     rom_uart_puts("hola");   // ok: nada pendiente en ptr1
 *     x = *p;                  // p se carga en A/X justo antes de usarse
 *
 * Lo que NO hay que hacer es llamar a una funcion de la ROM dentro de una
 * expresion que mantenga un puntero vivo en ptr1, ni confiar en Y despues
 * de uart_puts.
 *
 * Las funciones que solo leen hardware y devuelven un byte
 * (uart_rx_ready, uart_tx_ready, spi_receive, sd_is_ready...)
 * no tocan zero page: solo destruyen A y X.
 *
 * RECOMENDACION: si un programa necesitaba Y o el puntero despues de
 * llamar a uart_puts, guardarlos o usar una copia propia.
 */

#ifndef ROMAPI_H
#define ROMAPI_H

#include <stdint.h>


/* ===========================================================================
 * 1. DIRECCIONES DE LA JUMP TABLE
 * =========================================================================== */

#define ROMAPI_BASE             0xBF00

/* --- SD Card --- */
#define ROMAPI_SD_INIT          0xBF00
#define ROMAPI_SD_READ_SECTOR   0xBF72
#define ROMAPI_SD_WRITE_SECTOR  0xBF75
#define ROMAPI_SD_IS_READY      0xBF78
#define ROMAPI_SD_GET_TYPE      0xBF7B

/* --- Archivos ---
 * Desde la v3.0.0 son FAT16/FAT32 (solo el directorio raiz, nombres 8.3,
 * hasta 65535 bytes por archivo). Conservan los nombres mfs_* de MicroFS y
 * el mismo comportamiento: create reserva el tamaño y deja el archivo
 * abierto, write no agranda el archivo, list da los primeros 16. */
#define ROMAPI_MFS_MOUNT        0xBF03
#define ROMAPI_MFS_OPEN         0xBF06
#define ROMAPI_MFS_READ         0xBF09    /* [ZP] usa $F0-$F3 */
#define ROMAPI_MFS_CLOSE        0xBF0C
#define ROMAPI_MFS_GET_SIZE     0xBF0F
#define ROMAPI_MFS_LIST         0xBF12    /* [ZP] usa $F4-$F6 */
#define ROMAPI_MFS_READ_EXT     0xBF27    /* [ZP] usa $F0-$F3 */
#define ROMAPI_MFS_CREATE       0xBF3C    /* [ZP] usa $F4-$F7 */
#define ROMAPI_MFS_WRITE        0xBF3F    /* [ZP] usa $F4-$F7 */
#define ROMAPI_MFS_DELETE       0xBF42
#define ROMAPI_MFS_FORMAT       0xBF45
#define ROMAPI_MFS_SEEK         0xBF84

/* --- UART --- */
#define ROMAPI_UART_INIT        0xBF15
#define ROMAPI_UART_PUTC        0xBF18
#define ROMAPI_UART_GETC        0xBF1B
#define ROMAPI_UART_PUTS        0xBF1E
#define ROMAPI_UART_RX_READY    0xBF21
#define ROMAPI_UART_TX_READY    0xBF24
#define ROMAPI_UART_CLEAR_ERRORS 0xBF36
#define ROMAPI_UART_SET_BAUDRATE 0xBF39

/* --- XMODEM --- */
#define ROMAPI_XMODEM_RECV      0xBF2A

/* --- Timer --- */
#define ROMAPI_GET_MICROS       0xBF2D
#define ROMAPI_DELAY_US         0xBF30
#define ROMAPI_DELAY_MS         0xBF33

/* --- SPI --- */
#define ROMAPI_SPI_INIT         0xBF48
#define ROMAPI_SPI_SELECT       0xBF4B
#define ROMAPI_SPI_DESELECT     0xBF4E
#define ROMAPI_SPI_TRANSFER     0xBF51
#define ROMAPI_SPI_SEND         0xBF54
#define ROMAPI_SPI_RECEIVE      0xBF57
#define ROMAPI_SPI_BUSY         0xBF5A

/* --- I2C --- */
#define ROMAPI_I2C_INIT         0xBF5D
#define ROMAPI_I2C_START        0xBF60
#define ROMAPI_I2C_STOP         0xBF63
#define ROMAPI_I2C_WRITE_BYTE   0xBF66
#define ROMAPI_I2C_READ_BYTE    0xBF69
#define ROMAPI_I2C_WRITE        0xBF6C    /* usa stack - no wrapper */
#define ROMAPI_I2C_READ         0xBF6F    /* usa stack - no wrapper */

/* --- Identificador ROM API --- */
#define ROMAPI_MAGIC_ADDR       0xBF87
#define ROMAPI_MAGIC            "ROMAPI"
#define ROMAPI_VERSION_ADDR     0xBF8D    /* $31 = v3.1 (carpetas), $32 = v3.2 (fat_readdir) */

/* --- Carpetas (v3.1.0+) --- */
#define ROMAPI_FAT_CD           0xBF8E
#define ROMAPI_FAT_MKDIR        0xBF91
#define ROMAPI_FAT_RMDIR        0xBF94
#define ROMAPI_FAT_CWD          0xBF97
#define ROMAPI_FAT_DIRLIST      0xBF9A    /* [ZP] usa $F4-$F6 */
#define ROMAPI_FAT_READDIR      0xBF9D    /* [ZP] usa $F0-$F4, v3.2.0+ */

/* --- Carga y ejecución desde SD --- */
#define ROMAPI_MFS_LOAD_FILE    0xBF7E
#define ROMAPI_MFS_LOAD_RUN     0xBF81


/* ===========================================================================
 * 1b. REGISTROS DE HARDWARE (no forman parte de la ROM API)
 * ===========================================================================
 * Son flip-flops del FPGA, no código del monitor. Se declaran aquí porque
 * un programa que use la ROM API los necesita igualmente.
 * Documentación completa: fpga-6502-16k, docs/03-FORMATOS-Y-MEMORIA.md.
 */

/* $C004, bit 0: flag de usuario persistente.
 *
 *   bit 0 = 1 -> al reiniciar, el monitor NO ejecuta BOOT.INI (va al prompt)
 *   bit 0 = 0 -> al reiniciar, el monitor SI ejecuta BOOT.INI
 *
 * Sobrevive al reset de CPU (botón S1 y reset por software); solo se pierde
 * al recargar el bitstream. Los bits 7-1 siempre leen 0.
 *
 * Uso típico al terminar un programa:
 *     SYSFLAGS = SYSFLAG_NOBOOT;   // volver al prompt
 *     __asm__("jmp ($FFFC)");
 */
#define SYSFLAGS                (*(volatile unsigned char *)0xC004)
#define SYSFLAG_NOBOOT          0x01


/* ===========================================================================
 * 2. MACROS DE LLAMADA (fastcall - funcionan desde programas externos)
 * ===========================================================================
 * Estas funciones usan solo registros A/X, sin stack de CC65.
 * Se pueden llamar directamente desde cualquier programa.
 * =========================================================================== */

/* --- SD Card --- */
#define rom_sd_init()           (((uint8_t (*)(void))ROMAPI_SD_INIT)())
#define rom_sd_is_ready()       (((uint8_t (*)(void))ROMAPI_SD_IS_READY)())
#define rom_sd_get_type()       (((uint8_t (*)(void))ROMAPI_SD_GET_TYPE)())

/* --- Archivos (fastcall) --- */
#define rom_mfs_mount()         (((uint8_t (*)(void))ROMAPI_MFS_MOUNT)())
#define rom_mfs_seek(offset)    (((uint8_t (*)(uint16_t))ROMAPI_MFS_SEEK)(offset))
#define rom_mfs_open(name)      \
    (*(volatile uint16_t*)0xF4 = (uint16_t)(name), \
     ((uint8_t (*)(void))ROMAPI_MFS_OPEN)())
#define rom_mfs_close()         (((void (*)(void))ROMAPI_MFS_CLOSE)())
#define rom_mfs_get_size()      (((uint16_t (*)(void))ROMAPI_MFS_GET_SIZE)())
#define rom_mfs_delete(name)    \
    (*(volatile uint16_t*)0xF4 = (uint16_t)(name), \
     ((uint8_t (*)(void))ROMAPI_MFS_DELETE)())
#define rom_mfs_format()        (((uint8_t (*)(void))ROMAPI_MFS_FORMAT)())

/* --- Carpetas (fastcall, v3.1.0+). Las mfs_* trabajan en la carpeta
 *     actual. fat_cd acepta rutas: "JUEGOS", "/JUEGOS/NIVEL1", "..", "/";
 *     si falla no cambia de carpeta. La ruta tiene como mucho 39
 *     caracteres (si no, MFS_ERR_FULL). rmdir solo borra carpetas vacias
 *     (si no, MFS_ERR_NOTEMPTY). --- */
#define rom_has_dirs()          (*(volatile uint8_t*)ROMAPI_VERSION_ADDR >= 0x31)
#define rom_has_readdir()       (*(volatile uint8_t*)ROMAPI_VERSION_ADDR >= 0x32)
#define rom_fat_cd(path)        (((uint8_t (*)(const char*))ROMAPI_FAT_CD)(path))
#define rom_fat_mkdir(name)     (((uint8_t (*)(const char*))ROMAPI_FAT_MKDIR)(name))
#define rom_fat_rmdir(name)     (((uint8_t (*)(const char*))ROMAPI_FAT_RMDIR)(name))
#define rom_fat_cwd()           (((const char* (*)(void))ROMAPI_FAT_CWD)())

/* --- UART --- */
#define rom_uart_init()         (((void (*)(void))ROMAPI_UART_INIT)())
#define rom_uart_putc(c)        (((void (*)(char))ROMAPI_UART_PUTC)(c))
#define rom_uart_getc()         (((char (*)(void))ROMAPI_UART_GETC)())
#define rom_uart_puts(s)        (((void (*)(const char*))ROMAPI_UART_PUTS)(s))
#define rom_uart_rx_ready()     (((uint8_t (*)(void))ROMAPI_UART_RX_READY)())
#define rom_uart_tx_ready()     (((uint8_t (*)(void))ROMAPI_UART_TX_READY)())
#define rom_uart_clear_errors() (((void (*)(void))ROMAPI_UART_CLEAR_ERRORS)())
#define rom_uart_set_baudrate(d) (((void (*)(uint16_t))ROMAPI_UART_SET_BAUDRATE)(d))

/* --- XMODEM --- */
#define rom_xmodem_receive(addr) (((int (*)(unsigned int))ROMAPI_XMODEM_RECV)(addr))

/* --- Timer --- */
#define rom_get_micros()        (((uint32_t (*)(void))ROMAPI_GET_MICROS)())
#define rom_delay_us(us)        (((void (*)(uint16_t))ROMAPI_DELAY_US)(us))
#define rom_delay_ms(ms)        (((void (*)(uint16_t))ROMAPI_DELAY_MS)(ms))

/* --- SPI --- */
#define rom_spi_init()          (((void (*)(void))ROMAPI_SPI_INIT)())
#define rom_spi_select(m)       (((void (*)(uint8_t))ROMAPI_SPI_SELECT)(m))
#define rom_spi_deselect()      (((void (*)(void))ROMAPI_SPI_DESELECT)())
#define rom_spi_transfer(d)     (((uint8_t (*)(uint8_t))ROMAPI_SPI_TRANSFER)(d))
#define rom_spi_send(d)         (((void (*)(uint8_t))ROMAPI_SPI_SEND)(d))
#define rom_spi_receive()       (((uint8_t (*)(void))ROMAPI_SPI_RECEIVE)())
#define rom_spi_busy()          (((uint8_t (*)(void))ROMAPI_SPI_BUSY)())

/* --- I2C (fastcall - funciones basicas) --- */
#define rom_i2c_init()          (((void (*)(void))ROMAPI_I2C_INIT)())
#define rom_i2c_start(dev,rw)   (((uint8_t (*)(uint8_t, uint8_t))ROMAPI_I2C_START)(dev, rw))
#define rom_i2c_stop()          (((void (*)(void))ROMAPI_I2C_STOP)())
#define rom_i2c_write_byte(d)   (((uint8_t (*)(uint8_t))ROMAPI_I2C_WRITE_BYTE)(d))
#define rom_i2c_read_byte(a)    (((uint8_t (*)(uint8_t))ROMAPI_I2C_READ_BYTE)(a))


/* ===========================================================================
 * 3. ZP WRAPPERS - Para funciones que usan stack de CC65
 * ===========================================================================
 * 
 * 
 *   ?POR QU EXISTEN ESTOS WRAPPERS?                            
 *   El monitor guarda su stack pointer de CC65 en ZP $000E.     
 *   Los programas externos tienen el suyo en otra direccion     
 *   (ej: $0026). Si un programa externo llama a una funcion     
 *   que lee parametros del stack, lee de $000E en vez de su     
 *   propio stack, obteniendo basura.                            
 *                                                               
 *   Los wrappers ZP resuelven esto: el programa externo         
 *   escribe los parametros en direcciones fijas de Zero Page,   
 *   y el wrapper en la ROM los pasa al stack correcto.          
 *                                                               
 *   ZP usado: $F0-$F7 (8 bytes, libres para el usuario)        
 * 
 * 
 * Las macros _via_zp escriben los parametros en ZP y llaman a la
 * funcion. No necesitas tocar ZP manualmente.
 * =========================================================================== */

/* mfs_read:   $F0-$F1 = buf ptr,  $F2-$F3 = len */
#define rom_mfs_read_via_zp(buf, len) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(buf), \
     *(volatile uint16_t*)0xF2 = (len), \
     ((uint16_t (*)(void))ROMAPI_MFS_READ)())

/* mfs_read_ext:  $F0-$F1 = buf ptr,  $F2-$F3 = len (version original) */
#define rom_mfs_read_ext() \
    ((uint16_t (*)(void))ROMAPI_MFS_READ_EXT)()

/* mfs_list:  $F4 = index,  $F5-$F6 = info ptr */
typedef struct {
    char     name[12];
    uint16_t size;
    uint8_t  index;
} rom_mfs_fileinfo_t;

#define rom_mfs_list_via_zp(index, info) \
    (*(volatile uint8_t*)0xF4 = (index), \
     *(volatile uint16_t*)0xF5 = (uint16_t)(info), \
     ((uint8_t (*)(void))ROMAPI_MFS_LIST)())

/* fat_dirlist (v3.1.0+):  $F4 = index (0-127),  $F5-$F6 = info ptr.
 * Como mfs_list, pero da las subcarpetas de la carpeta actual (size = 0).
 * Retorna MFS_ERR_NOTFOUND cuando no hay mas. */
#define rom_fat_dirlist_via_zp(index, info) \
    (*(volatile uint8_t*)0xF4 = (index), \
     *(volatile uint16_t*)0xF5 = (uint16_t)(info), \
     ((uint8_t (*)(void))ROMAPI_FAT_DIRLIST)())

/* fat_readdir (v3.2.0+):  $F0-$F1 = buffer,  $F2-$F3 = primera entrada
 * (0 = la primera),  $F4 = cuantas como mucho (1-255).
 * Lee la carpeta actual de una sola pasada: copia archivos y carpetas
 * visibles (sin . y ..), en el orden del disco, como registros
 * rom_fat_dirent_t, y retorna cuantos copio (0 = no hay mas). Mucho mas
 * rapido que pedir las entradas de una en una; sin el limite de 16 de
 * mfs_list. Para mas de 255, llamar otra vez con primera = 255, 510... */
typedef struct {
    char     name[12];      /* terminado en 0 */
    uint16_t size;          /* 0 en las carpetas */
    uint8_t  type;          /* FAT_TYPE_FILE o FAT_TYPE_DIR */
    uint8_t  reserved;      /* 0 */
} rom_fat_dirent_t;
#define FAT_TYPE_FILE   0
#define FAT_TYPE_DIR    1

#define rom_fat_readdir_via_zp(buf, first, max) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(buf), \
     *(volatile uint16_t*)0xF2 = (first), \
     *(volatile uint8_t*)0xF4 = (max), \
     ((uint8_t (*)(void))ROMAPI_FAT_READDIR)())

/* mfs_create:  $F4-$F5 = name ptr,  $F6-$F7 = size */
#define rom_mfs_create_via_zp(name, size) \
    (*(volatile uint16_t*)0xF4 = (uint16_t)(name), \
     *(volatile uint16_t*)0xF6 = (size), \
     ((uint8_t (*)(void))ROMAPI_MFS_CREATE)())

/* mfs_write:  $F4-$F5 = buf ptr,  $F6-$F7 = len */
#define rom_mfs_write_via_zp(buf, len) \
    (*(volatile uint16_t*)0xF4 = (uint16_t)(buf), \
     *(volatile uint16_t*)0xF6 = (len), \
     ((uint16_t (*)(void))ROMAPI_MFS_WRITE)())

/* sd_read_sector:  $F0-$F3 = sector (uint32),  $F4-$F5 = buf ptr */
#define rom_sd_read_sector_via_zp(sector, buf) \
    (*(volatile uint32_t*)0xF0 = (sector), \
     *(volatile uint16_t*)0xF4 = (uint16_t)(buf), \
     ((uint8_t (*)(void))ROMAPI_SD_READ_SECTOR)())

/* sd_write_sector: $F0-$F3 = sector (uint32),  $F4-$F5 = buf ptr */
#define rom_sd_write_sector_via_zp(sector, buf) \
    (*(volatile uint32_t*)0xF0 = (sector), \
     *(volatile uint16_t*)0xF4 = (uint16_t)(buf), \
     ((uint8_t (*)(void))ROMAPI_SD_WRITE_SECTOR)())

/* mfs_load_file: Carga archivo SD a memoria */
/*   $F4-$F5 = nombre archivo, $F6-$F7 = direccion destino */
#define rom_mfs_load_file(name, addr) \
    (*(volatile uint16_t*)0xF4 = (uint16_t)(name), \
     *(volatile uint16_t*)0xF6 = (addr), \
     ((void (*)(void))ROMAPI_MFS_LOAD_FILE)())

/* mfs_load_run: Carga archivo SD y lo ejecuta */
/*   $F4-$F5 = nombre archivo, $F6-$F7 = direccion destino */
#define rom_mfs_load_run(name, addr) \
    (*(volatile uint16_t*)0xF4 = (uint16_t)(name), \
     *(volatile uint16_t*)0xF6 = (addr), \
     ((void (*)(void))ROMAPI_MFS_LOAD_RUN)())


/* ===========================================================================
 * 4. CONSTANTES DE BAUDRATE UART
 * ===========================================================================
 * Divisores para CLK 6.75 MHz. Usar con rom_uart_set_baudrate().
 * =========================================================================== */
#define ROM_UART_BAUD_9600      703     /* $02BF */
#define ROM_UART_BAUD_19200     351     /* $015F */
#define ROM_UART_BAUD_38400     175     /* $00AF */
#define ROM_UART_BAUD_57600     117     /* $0075 */
#define ROM_UART_BAUD_115200    58      /* $003A - Por defecto */


/* ===========================================================================
 * 5. CDIGOS DE ERROR
 * =========================================================================== */

/* SD Card */
#define SD_OK               0x00
#define SD_ERROR_TIMEOUT    0x01
#define SD_ERROR_CMD        0x02
#define SD_ERROR_INIT       0x03
#define SD_ERROR_READ       0x04
#define SD_ERROR_WRITE      0x05

/* Archivos (mfs_*) */
#define MFS_OK              0
#define MFS_ERR_DISK        1
#define MFS_ERR_NOFS        2   /* la SD no tiene FAT16/FAT32 */
#define MFS_ERR_NOTFOUND    3
#define MFS_ERR_FULL        4
#define MFS_ERR_EXISTS      5
#define MFS_ERR_NOTEMPTY    6   /* fat_rmdir: la carpeta tiene archivos */

/* XMODEM */
#define XMODEM_ERROR_TIMEOUT   -1
#define XMODEM_ERROR_CANCELLED -2
#define XMODEM_ERROR_SYNC      -3
#define XMODEM_ERROR_CHECKSUM  -4


/* ===========================================================================
 * 6. EJEMPLOS DE USO
 * ===========================================================================
 * 
 *  Guardar archivo en SD (via ZP wrapper)
 *   rom_mfs_delete("TEST.TXT");           // eliminar si existe
 *   rom_mfs_create_via_zp("TEST.TXT", len); // crear (abre internamente)
 *   rom_mfs_write_via_zp(buffer, len);     // escribir datos
 *   rom_mfs_close();                       // cerrar
 *
 *  Leer archivo de SD (via ZP wrapper)
 *   rom_mfs_open("TEST.TXT");
 *   uint16_t size = rom_mfs_get_size();
 *   rom_mfs_read_via_zp(buffer, size);
 *   rom_mfs_close();
 * 
 *  Listar archivos (via ZP wrapper) 
 *   rom_mfs_fileinfo_t info;
 *   for (uint8_t i = 0; i < 16; i++) {
 *       if (rom_mfs_list_via_zp(i, &info) == MFS_OK) {
 *           // info.name, info.size
 *       }
 *   }
 * 
 *  Carpetas (v3.1.0+)
 *   if (rom_has_dirs()) {
 *       rom_fat_mkdir("JUEGOS");
 *       if (rom_fat_cd("/JUEGOS") == MFS_OK) {
 *           // rom_mfs_open, create, list... ahora trabajan en /JUEGOS
 *           rom_uart_puts(rom_fat_cwd());   // "/JUEGOS"
 *       }
 *       for (i = 0; rom_fat_dirlist_via_zp(i, &info) == MFS_OK; i++) {
 *           // info.name = nombre de cada subcarpeta
 *       }
 *       rom_fat_cd("..");
 *   }
 *
 *  Sector raw (via ZP wrapper)
 *   rom_sd_read_sector_via_zp(0, buffer);  // leer sector 0
 * 
 *  UART (fastcall, directo) 
 *   rom_uart_puts("Hola!\r\n");
 *   char c = rom_uart_getc();
 * 
 *  SPI (fastcall, directo) 
 *   rom_spi_init();
 *   rom_spi_select(0x01);        // CS=bit0
 *   uint8_t r = rom_spi_transfer(0xFF);
 *   rom_spi_deselect();
 * 
 *  I2C (fastcall, directo) 
 *   rom_i2c_init();
 *   // rom_i2c_start no funciona con un stack propio: ver NOTA de i2c_start
 *   uint8_t d = rom_i2c_read_byte(0);  // NACK = last byte
 * 
 *  Timer (fastcall, directo) 
 *   rom_delay_ms(500);
 *   uint32_t t = rom_get_micros();
 * 
 *  XMODEM (fastcall, directo) 
 *   int n = rom_xmodem_receive(0x1000);
 *   if (n > 0) {  // OK, n bytes  }
 * 
 *  Video (v2.8.0+, ver seccion 4)
 *   if (rom_vc_present()) {
 *       rom_vc_wait_ready();
 *       rom_vc_put_str(5, 3, "HOLA");
 *   }
 *
 *  Deteccion de ROM API 
 *   if (*(uint16_t*)ROMAPI_MAGIC_ADDR == *(uint16_t*)"RO") {
 *       // ROM API presente
 *   }
 */

/* Novedades del core de video (las constantes VC_* estan en el video.h de
 * videocore-6502-cc65):
 *
 * - Patrones de sprite: 128 (0-127) desde fpga-6502-16k e4c959b.
 *   rom_vc_load_spr_pattern acepta 0-127 y rom_vc_clear_spr_patterns borra
 *   los 128 (monitor v3.2.2).
 *
 * - 8 paletas de fondo y 8 de sprite (monitor v3.3.0). PAL_PTR ($D813) es de
 *   6 bits: 0-15 fondo 0-3, 16-31 sprite 0-3, 32-47 fondo 4-7, 48-63
 *   sprite 4-7. rom_vc_pal_set_bg/spr y rom_vc_pal_load_bg/spr aceptan
 *   paleta 0-7 (y para sprites tambien $08-$0B, VC_SPPAL_4..7) y calculan la
 *   entrada; rom_vc_put_str_pal acepta paleta 0-7.
 *   En los FLAGS del sprite la paleta no es contigua: bits 1:0 = paleta(1:0)
 *   y bit 3 = paleta(2) (el bit 2 es el bit 8 de X). rom_vc_sprite16_set
 *   respeta el bit 3.
 *
 * - Atributo de celda (monitor v3.3.0): bits 2:0 = paleta (0-7), bit 4 =
 *   SOLIDO, bit 5 = FLIP_X, bit 6 = FLIP_Y, bit 7 = PRIO (la celda tapa a
 *   los sprites); bit 3 reservado. rom_vc_set_cell_attr(col, fila, paleta,
 *   flags) los combina (flags = bits 7:4).
 *
 * Con un bitstream anterior (4+4 paletas, sin flips de tile) esos bits se
 * ignoran: las paletas 4-7 se ven como 0-3, y como su PAL_PTR era de 5 bits,
 * escribir las paletas 4-7 pisa las 0-3. */

/* VIDEO-INICIO: generado por scripts/gen_romvideo.py, no editar a mano */
/* ===========================================================================
 * 4. VIDEO EN ROM (monitor v2.8.0 o posterior)
 * ===========================================================================
 * Las funciones de videocore-6502-cc65, con una tabla propia en $BE40.
 * Comprobar rom_vc_present() antes de usarlas: en un monitor anterior las
 * llamadas fallan.
 *
 * El ultimo parametro va en A (o A/X) y los demas en $F0.., empezando por el
 * mas cercano al ultimo. Destruyen A, X, Y y los temporales del monitor
 * ($16-$1F). No llamar a la ROM API dentro de los argumentos, ni a la vez
 * desde el programa y una IRQ: comparten $F0-$F7.
 *
 * Alternativa: enlazar romvideo/output/vcrom.lib y usar video.h (vc_*).
 * =========================================================================== */

#define ROMAPI_VC_BASE          0xBE40    /* firma "VC" + version */

/* 1 = la ROM incluye el video */
#define rom_vc_present() \
    (*(const uint8_t*)0xBE40 == 0x56 && *(const uint8_t*)0xBE41 == 0x43 && \
     *(const uint8_t*)0xBE42 != 0)

/* Version de la tabla: 1 = monitor v2.8.0+; 2 = v3.3.0+, con las rutinas de
 * 8+8 paletas (paleta 0-7 en pal_set/pal_load/put_str_pal y bit 3 de FLAGS
 * respetado en sprite16_set) */
#define rom_vc_version()  (*(const uint8_t*)0xBE42)

/* Para rom_vc_sprite_set */
typedef struct {
    uint8_t  x_lo, y, tile, flags, coll;
} rom_vc_sprite_t;

/* Para rom_vc_box_* */
typedef struct {
    uint16_t x, y, w, h;
} rom_vc_box_t;

/* --- Direcciones --- */
#define ROMAPI_VC_WAIT_READY           0xBE43
#define ROMAPI_VC_WAIT_VBLANK          0xBE46
#define ROMAPI_VC_WAIT_VBLANK_END      0xBE49
#define ROMAPI_VC_STATUS               0xBE4C
#define ROMAPI_VC_WAIT_SETUP           0xBE4F
#define ROMAPI_VC_CLEAR_VRAM           0xBE52
#define ROMAPI_VC_TEXT_INIT            0xBE55
#define ROMAPI_VC_CLEAR_ATTR           0xBE58
#define ROMAPI_VC_CLEAR_BG_PATTERNS    0xBE5B
#define ROMAPI_VC_CLEAR_SPR_PATTERNS   0xBE5E
#define ROMAPI_VC_CLEAR_OAM            0xBE61
#define ROMAPI_VC_SOLID_HIT            0xBE64
#define ROMAPI_VC_SET_FONT_COLOR       0xBE67
#define ROMAPI_VC_FILL_TILEMAP         0xBE6A
#define ROMAPI_VC_COPY_TILEMAP         0xBE6D
#define ROMAPI_VC_COPY_ATTR            0xBE70
#define ROMAPI_VC_BLIT_SCREEN          0xBE73
#define ROMAPI_VC_SET_SCROLL_X         0xBE76
#define ROMAPI_VC_SET_SCROLL_Y         0xBE79
#define ROMAPI_VC_PAL_PTR              0xBE7C
#define ROMAPI_VC_SET_BGCOLOR          0xBE7F
#define ROMAPI_VC_SPRITE_DISABLE       0xBE82
#define ROMAPI_VC_CELL                 0xBE85
#define ROMAPI_VC_SET_RASTER           0xBE88
#define ROMAPI_VC_PAL_SET              0xBE8B
#define ROMAPI_VC_PAL_LOAD_BG          0xBE8E
#define ROMAPI_VC_PAL_LOAD_SPR         0xBE91
#define ROMAPI_VC_FREE_CELL            0xBE94
#define ROMAPI_VC_SPRITE_SET           0xBE97
#define ROMAPI_VC_SET_BAND2_SCROLL     0xBE9A
#define ROMAPI_VC_SET_BAND3_SCROLL     0xBE9D
#define ROMAPI_VC_PAL_SET_BG           0xBEA0
#define ROMAPI_VC_PAL_SET_SPR          0xBEA3
#define ROMAPI_VC_PUT_CELL             0xBEA6
#define ROMAPI_VC_PUT_CHAR             0xBEA9
#define ROMAPI_VC_PUT_ATTR             0xBEAC
#define ROMAPI_VC_PUT_STR              0xBEAF
#define ROMAPI_VC_OAM_PUT              0xBEB2
#define ROMAPI_VC_BOX_OVERLAP          0xBEB5
#define ROMAPI_VC_WRITE                0xBEB8
#define ROMAPI_VC_LOAD_BG_PATTERN      0xBEBB
#define ROMAPI_VC_LOAD_SPR_PATTERN     0xBEBE
#define ROMAPI_VC_PAL_LOAD             0xBEC1
#define ROMAPI_VC_SET_CELL_ATTR        0xBEC4
#define ROMAPI_VC_PUT_STR_PAL          0xBEC7
#define ROMAPI_VC_LOAD_TILES           0xBECA
#define ROMAPI_VC_SPRITE_MOVE          0xBECD
#define ROMAPI_VC_BOX_CONTAINS         0xBED0
#define ROMAPI_VC_SPRITE16_SET         0xBED3
#define ROMAPI_VC_BOX_FROM_SPRITE      0xBED6

/* --- Llamadas --- */
#define rom_vc_wait_ready() \
    (((void (*)(void))ROMAPI_VC_WAIT_READY)())
#define rom_vc_wait_vblank() \
    (((void (*)(void))ROMAPI_VC_WAIT_VBLANK)())
#define rom_vc_wait_vblank_end() \
    (((void (*)(void))ROMAPI_VC_WAIT_VBLANK_END)())
#define rom_vc_status() \
    (((uint8_t (*)(void))ROMAPI_VC_STATUS)())
#define rom_vc_wait_setup() \
    (((void (*)(void))ROMAPI_VC_WAIT_SETUP)())
#define rom_vc_clear_vram() \
    (((void (*)(void))ROMAPI_VC_CLEAR_VRAM)())
#define rom_vc_text_init() \
    (((void (*)(void))ROMAPI_VC_TEXT_INIT)())
#define rom_vc_clear_attr() \
    (((void (*)(void))ROMAPI_VC_CLEAR_ATTR)())
#define rom_vc_clear_bg_patterns() \
    (((void (*)(void))ROMAPI_VC_CLEAR_BG_PATTERNS)())
#define rom_vc_clear_spr_patterns() \
    (((void (*)(void))ROMAPI_VC_CLEAR_SPR_PATTERNS)())
#define rom_vc_clear_oam() \
    (((void (*)(void))ROMAPI_VC_CLEAR_OAM)())
#define rom_vc_solid_hit() \
    (((uint8_t (*)(void))ROMAPI_VC_SOLID_HIT)())
#define rom_vc_set_font_color(color) \
    (((void (*)(uint8_t))ROMAPI_VC_SET_FONT_COLOR)((uint8_t)(color)))
#define rom_vc_fill_tilemap(tile) \
    (((void (*)(uint8_t))ROMAPI_VC_FILL_TILEMAP)((uint8_t)(tile)))
#define rom_vc_copy_tilemap(src) \
    (((void (*)(uint16_t))ROMAPI_VC_COPY_TILEMAP)((uint16_t)(src)))
#define rom_vc_copy_attr(src) \
    (((void (*)(uint16_t))ROMAPI_VC_COPY_ATTR)((uint16_t)(src)))
#define rom_vc_blit_screen(src) \
    (((void (*)(uint16_t))ROMAPI_VC_BLIT_SCREEN)((uint16_t)(src)))
#define rom_vc_set_scroll_x(x) \
    (((void (*)(uint16_t))ROMAPI_VC_SET_SCROLL_X)((uint16_t)(x)))
#define rom_vc_set_scroll_y(y) \
    (((void (*)(uint16_t))ROMAPI_VC_SET_SCROLL_Y)((uint16_t)(y)))
#define rom_vc_pal_ptr(entrada) \
    (((void (*)(uint8_t))ROMAPI_VC_PAL_PTR)((uint8_t)(entrada)))
#define rom_vc_set_bgcolor(rgb444) \
    (((void (*)(uint16_t))ROMAPI_VC_SET_BGCOLOR)((uint16_t)(rgb444)))
#define rom_vc_sprite_disable(spr) \
    (((void (*)(uint8_t))ROMAPI_VC_SPRITE_DISABLE)((uint8_t)(spr)))
#define rom_vc_cell(col, row) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(col), \
     ((uint16_t (*)(uint8_t))ROMAPI_VC_CELL)((uint8_t)(row)))
#define rom_vc_set_raster(line0, line1) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(line0), \
     ((void (*)(uint8_t))ROMAPI_VC_SET_RASTER)((uint8_t)(line1)))
#define rom_vc_pal_set(entrada, rgb444) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(entrada), \
     ((void (*)(uint16_t))ROMAPI_VC_PAL_SET)((uint16_t)(rgb444)))
#define rom_vc_pal_load_bg(pal, colores4) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(pal), \
     ((void (*)(uint16_t))ROMAPI_VC_PAL_LOAD_BG)((uint16_t)(colores4)))
#define rom_vc_pal_load_spr(pal, colores4) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(pal), \
     ((void (*)(uint16_t))ROMAPI_VC_PAL_LOAD_SPR)((uint16_t)(colores4)))
#define rom_vc_free_cell(col, row) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(col), \
     ((void (*)(uint8_t))ROMAPI_VC_FREE_CELL)((uint8_t)(row)))
#define rom_vc_sprite_set(spr, s) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(spr), \
     ((void (*)(uint16_t))ROMAPI_VC_SPRITE_SET)((uint16_t)(s)))
#define rom_vc_set_band2_scroll(x, y) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(x), \
     ((void (*)(uint16_t))ROMAPI_VC_SET_BAND2_SCROLL)((uint16_t)(y)))
#define rom_vc_set_band3_scroll(x, y) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(x), \
     ((void (*)(uint16_t))ROMAPI_VC_SET_BAND3_SCROLL)((uint16_t)(y)))
#define rom_vc_pal_set_bg(pal, color, rgb444) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(color), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(pal), \
     ((void (*)(uint16_t))ROMAPI_VC_PAL_SET_BG)((uint16_t)(rgb444)))
#define rom_vc_pal_set_spr(pal, color, rgb444) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(color), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(pal), \
     ((void (*)(uint16_t))ROMAPI_VC_PAL_SET_SPR)((uint16_t)(rgb444)))
#define rom_vc_put_cell(col, row, tile) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(row), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(col), \
     ((void (*)(uint8_t))ROMAPI_VC_PUT_CELL)((uint8_t)(tile)))
#define rom_vc_put_char(col, row, c) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(row), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(col), \
     ((void (*)(uint8_t))ROMAPI_VC_PUT_CHAR)((uint8_t)(c)))
#define rom_vc_put_attr(col, row, attr) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(row), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(col), \
     ((void (*)(uint8_t))ROMAPI_VC_PUT_ATTR)((uint8_t)(attr)))
#define rom_vc_put_str(col, row, str) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(row), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(col), \
     ((void (*)(uint16_t))ROMAPI_VC_PUT_STR)((uint16_t)(str)))
#define rom_vc_oam_put(spr, field, data) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(field), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(spr), \
     ((void (*)(uint8_t))ROMAPI_VC_OAM_PUT)((uint8_t)(data)))
#define rom_vc_box_overlap(a, b) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(a), \
     ((uint8_t (*)(uint16_t))ROMAPI_VC_BOX_OVERLAP)((uint16_t)(b)))
#define rom_vc_write(area, addr, data) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(addr), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(area), \
     ((void (*)(uint8_t))ROMAPI_VC_WRITE)((uint8_t)(data)))
#define rom_vc_load_bg_pattern(tile, plan0, plan1) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(plan0), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(tile), \
     ((void (*)(uint16_t))ROMAPI_VC_LOAD_BG_PATTERN)((uint16_t)(plan1)))
#define rom_vc_load_spr_pattern(spr, plan0, plan1) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(plan0), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(spr), \
     ((void (*)(uint16_t))ROMAPI_VC_LOAD_SPR_PATTERN)((uint16_t)(plan1)))
#define rom_vc_pal_load(entrada, colores, count) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(colores), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(entrada), \
     ((void (*)(uint8_t))ROMAPI_VC_PAL_LOAD)((uint8_t)(count)))
#define rom_vc_set_cell_attr(col, row, pal, flags) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(pal), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(row), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(col), \
     ((void (*)(uint8_t))ROMAPI_VC_SET_CELL_ATTR)((uint8_t)(flags)))
#define rom_vc_put_str_pal(col, row, str, pal) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(str), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(row), \
     *(volatile uint8_t*)0xF3 = (uint8_t)(col), \
     ((void (*)(uint8_t))ROMAPI_VC_PUT_STR_PAL)((uint8_t)(pal)))
#define rom_vc_load_tiles(base, count, pat0, pat1) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(pat0), \
     *(volatile uint8_t*)0xF2 = (uint8_t)(count), \
     *(volatile uint8_t*)0xF3 = (uint8_t)(base), \
     ((void (*)(uint16_t))ROMAPI_VC_LOAD_TILES)((uint16_t)(pat1)))
#define rom_vc_sprite_move(spr, x, y, flags) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(y), \
     *(volatile uint16_t*)0xF1 = (uint16_t)(x), \
     *(volatile uint8_t*)0xF3 = (uint8_t)(spr), \
     ((void (*)(uint8_t))ROMAPI_VC_SPRITE_MOVE)((uint8_t)(flags)))
#define rom_vc_box_contains(box, px, py) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(px), \
     *(volatile uint16_t*)0xF2 = (uint16_t)(box), \
     ((uint8_t (*)(uint16_t))ROMAPI_VC_BOX_CONTAINS)((uint16_t)(py)))
#define rom_vc_sprite16_set(first, x, y, tile0, flags) \
    (*(volatile uint8_t*)0xF0 = (uint8_t)(tile0), \
     *(volatile uint8_t*)0xF1 = (uint8_t)(y), \
     *(volatile uint16_t*)0xF2 = (uint16_t)(x), \
     *(volatile uint8_t*)0xF4 = (uint8_t)(first), \
     ((void (*)(uint8_t))ROMAPI_VC_SPRITE16_SET)((uint8_t)(flags)))
#define rom_vc_box_from_sprite(box, x, y, size) \
    (*(volatile uint16_t*)0xF0 = (uint16_t)(y), \
     *(volatile uint16_t*)0xF2 = (uint16_t)(x), \
     *(volatile uint16_t*)0xF4 = (uint16_t)(box), \
     ((void (*)(uint8_t))ROMAPI_VC_BOX_FROM_SPRITE)((uint8_t)(size)))
/* VIDEO-FIN */

#endif /* ROMAPI_H */
