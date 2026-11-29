# 🚀 APP LAUNCHER - Monitor 6502

**Lanzador de aplicaciones** para el **Monitor 6502** en Tang Nano 9K. Escanea la SD Card, lista los binarios y las carpetas, y permite entrar en ellas, elegir un programa y ejecutarlo. La salida va **simultáneamente** a la terminal serie (UART), al **display HDMI** (core de vídeo) y al **display TM1638**. La entrada acepta UART, joystick Atari y los botones del TM1638.

> **Compatibilidad:** requiere el **Monitor 6502 v2.9.0 o posterior** y el
> hardware de **32 KB de RAM**.
> - Con el monitor **v3.2.0 o posterior** muestra **carpetas** y lista hasta
>   **254 entradas por carpeta** en páginas de 16 (usa `fat_readdir` de la ROM).
> - Con un monitor anterior (v2.9.0 a v3.1.0) lista los **16 primeros
>   archivos**, sin carpetas, como hasta ahora.
> - Con un monitor anterior a v2.9.0 (stack en `$3E00-$3FFF`) avisa por UART y
>   vuelve al monitor; para esos monitores, usar el commit `535f716`.

## 🎮 Controles

### UART (terminal serial)
| Tecla | Acción |
|-------|--------|
| `W` / `w` / `8` | Subir en la lista |
| `S` / `s` / `2` | Bajar en la lista |
| `A` / `a` / `4` | Página anterior |
| `D` / `d` / `6` | Página siguiente (desde la última, vuelve a la primera) |
| `ENTER` | Ejecutar el programa, o entrar en la carpeta |
| `Backspace` | Volver a la carpeta de arriba |
| `Q` / `q` | Salir al monitor |

### Joystick Atari (DB9)
| Dirección / Botón | Acción |
|-------|--------|
| **Arriba** | Subir en la lista (pasa a la página anterior) |
| **Abajo** | Bajar en la lista (pasa a la página siguiente) |
| **DERECHA** | Página siguiente (desde la última, vuelve a la primera) |
| **FIRE** | Ejecutar el programa, o entrar en la carpeta (`..` = subir) |
| **IZQUIERDA** | Encender/apagar el display del TM1638 |

El botón IZQUIERDA se añadió para **silenciar el ruido** que el módulo TM1638
inyecta en el audio: apagado, no circula corriente por los segmentos. No afecta
al resto de la entrada (UART y botones del TM1638 siguen funcionando).

### TM1638 Display
| Tecla | Acción |
|-------|--------|
| **Key 1 (S1)** | Subir en la lista |
| **Key 2 (S2)** | Bajar en la lista |
| **Key 3 (S3)** | Página anterior |
| **Key 4 (S4)** | Página siguiente |
| **Key 6 (S6)** | Volver a la carpeta de arriba |
| **Key 8 (S8)** | Ejecutar el programa, o entrar en la carpeta |
| **Key 7 (S7)** | Salir al monitor |

El display TM1638 muestra el **nombre** seleccionado (8 caracteres).

## ✨ Características

- ✅ Escanea automáticamente la SD Card al iniciar, en la carpeta actual del
  monitor (si se lanzó desde `/JUEGOS`, empieza ahí)
- ✅ **Carpetas** (monitor v3.2.0+): salen primero, con `<DIR>` y un icono de
  carpeta; la primera entrada de una subcarpeta es `..` para subir. La ruta se
  ve encima de la lista
- ✅ Hasta **254 entradas por carpeta** (monitor v3.2.0+), en **páginas de 16**;
  con un monitor anterior, 16 archivos
- ✅ Navegación por **UART**, **joystick** y **TM1638** simultánea
- ✅ Los binarios se cargan en `$0800` y se ejecutan automáticamente. Un
  programa lanzado desde una carpeta abre sus archivos (`.DAT`) en esa carpeta
- ✅ Apps de hasta **30.464 bytes** (`$0800-$7EFF`) con barra de carga
- ✅ Vídeo con las rutinas de la ROM (`rom_vc_*`), sin enlazar librerías
- ✅ Si la app retorna, vuelve al monitor
- ✅ Display TM1638 se apaga al salir al monitor
- ✅ HDMI: lista por páginas, panel de detalle con icono por tipo de archivo, contador y página, logo y fondo de estrellas animado
- ✅ Los archivos que no son programas (`.TXT`, `.DAT`, `.INI`...) se listan pero no se ejecutan; los archivos vacíos no se listan
- ✅ Display TM1638 apagable con el joystick (elimina ruido en el audio)
- ✅ `romapi.h` sin modificar

## 📋 Flujo de Operación

```
Inicio → SD init → mount → fat_readdir (o mfs_list) → Menú interactivo
                                              ↓
                   Navegar (W/S, A/D, joystick, K1-K4)
                                              ↓
          ENTER / FIRE / K8 sobre una carpeta → fat_cd → se relee la carpeta
          ENTER / FIRE / K8 sobre un programa → cargador en $7F00
                                              ↓
                      Repone el vídeo y ejecuta la app en $0800
                                              ↓
                             Si retorna → monitor ($8000)
```

## 📁 Estructura del Proyecto

```
LAUNCHER/
├── src/
│   ├── main.c          # ✅ Lanzador completo
│   ├── loader.s        # Cargador de apps, se ejecuta en $7F00
│   ├── gfx.c / gfx.h   # Gráficos del menú (gfx.c es generado)
│   ├── joy.c / joy.h   # Driver del joystick Atari (Puerto 1, bits 3-7)
│   └── startup.s       # Inicialización runtime C (CC65)
├── config/
│   └── programa.cfg    # Configuración del linker
├── include/
│   ├── romapi.h        # ROM API del Monitor 6502 (sin modificar)
│   └── tm1638.h        # Compatibilidad: redirige a la librería externa
├── tools/
│   └── gen_gfx.mjs     # Genera src/gfx.c (node tools/gen_gfx.mjs)
├── build/              # Objetos (generados)
├── output/
│   └── LAUNCHER.bin    # ✅ Binario final
├── makefile            # Compilación
└── README.md           # Este documento
```

No hay carpeta `lib/`: la librería TM1638 se
**referencia** desde su repositorio, no se copia. Ver más abajo.

## 📦 Librerías (referenciadas, no copiadas)

El driver del TM1638 se referencia desde su propio repositorio, que se
actualiza con `git pull`. El vídeo no necesita librería: viene en la ROM del
monitor (v2.8.0+) y se usa con las macros `rom_vc_*` de `include/romapi.h`.

```
D:\Proyectos\libs\tm1638-6502-cc65            # driver del display y teclado
├── src/tm1638.c
├── include/tm1638.h
└── docs/, tests/, examples/
```

El `makefile` apunta a ella con `TM1638_DIR`, y el orden de los `-I` importa
(ver comentario en el makefile).

## 📚 Documentación

| Documento | Contenido |
|-----------|-----------|
| Este README | Uso, controles y detalles técnicos del launcher |
| [`docs/EFECTO-BORROSO-PALETAS.md`](docs/EFECTO-BORROSO-PALETAS.md) | Por qué una paleta de bajo contraste hace que el texto se vea borroso, y cómo usar ese efecto a propósito (fundidos, translucidez, antialiasing) |

- Una sola copia del driver para todos los proyectos: se actualiza con
  `git pull` en el repositorio de la librería.
- El repositorio de la librería trae `docs/`, `examples/` y un banco de
  pruebas (`make test`, requiere `sim65`).
- `include/tm1638.h` de este proyecto queda como puente de compatibilidad:
  redirige a la librería. **No contiene declaraciones**, así que nunca se
  desincroniza del driver.

**Cómo se resuelve el `#include`.** El orden de los `-I` importa y está
deliberado: `$(TM1638_DIR)\include` va **antes** de `include`.

1. `-I src` → no está
2. `-I $(TM1638_DIR)\include` → encuentra el header real de la librería ✅

Por eso `include/tm1638.h` de este proyecto **nunca se compila**: solo existe
como puente para el código de la aplicación (`#include "tm1638.h"`), que así
no necesita saber dónde vive la librería. `tm1638.c` tampoco pasa por ningún
puente: se incluye a sí mismo con `"../include/tm1638.h"`.

⚠️ **No inviertas el orden de esos dos `-I`.** Si `include` fuera primero,
CC65 encontraría el puente, y su `#include "tm1638.h"` no continuaría al
siguiente directorio: las guardas se llaman distinto, así que el header real
nunca se incluiría y aparecería *Call to undeclared function
'tm1638_show_text'*. El puente está protegido con una guarda de nombre
distinto (`TM1638_BRIDGE_OMITIDO_AL_COMPILAR`) precisamente para eso: si algún
día se incluye, la guarda no colisiona con `TM1638_H` y el error es explícito
en vez de silencioso.

**Nota:** al apuntar a una ruta absoluta, el proyecto no compila en otra
máquina sin editar `TM1638_DIR`. Si necesitas portabilidad, la alternativa es
un submódulo de Git:

```bash
git submodule add <url-del-repo> lib/tm1638
git submodule update --init --recursive
```

y dejar `TM1638_DIR = lib\tm1638`.

## 🔧 Compilación

```bash
make        # Compilar el programa
make clean  # Limpiar archivos generados
make info   # Ver tamaño del binario
make map    # Ver mapa de memoria
```

Requiere **CC65** instalado en `D:\cc65` (ajustar en `makefile` si es necesario).

## 💾 Instalación en SD

1. Compilar con `make`
2. Copiar `output/LAUNCHER.bin` a la SD Card como `LAUNCHER`
3. En el monitor 6502:
   ```
   LOAD LAUNCHER 0800
   R 0800
   ```
4. Para que arranque solo al encender, crear en la raíz de la SD un archivo
   `BOOT.INI` que contenga solo `LAUNCHER`.

### Organizar la SD en carpetas (monitor v3.2.0+)

La tarjeta se puede preparar en el PC (FAT32) con una carpeta por tipo de
programa. El launcher empieza en la raíz (o en la carpeta desde la que se
cargó) y se entra en cada carpeta con ENTER / FIRE / K8:

```
SD (FAT32)
├── BOOT.INI          ← contiene "LAUNCHER"
├── LAUNCHER
├── JUEGOS\
│   ├── PACMAN.BIN
│   ├── TETRIS.BIN
│   └── RECORDS.DAT   ← lo crea el juego al lanzarlo desde esta carpeta
├── UTILS\
│   ├── VI.BIN
│   └── AS65.BIN
└── MUSICA\
    ├── SIDPLAY.BIN
    └── AIRWOLF.SID
```

- Nombres **8.3** (`PACMAN.BIN`). Los nombres largos del PC se ven con su
  nombre corto (`NOMBRE~1.BIN`).
- Cada juego lee y guarda sus archivos (`.DAT`) en la carpeta desde la que se
  lanza. Si un juego estaba en la raíz y se mueve a una carpeta, hay que mover
  también sus `.DAT`.
- Las carpetas también se crean desde el monitor: `MKDIR JUEGOS`, `CD JUEGOS`,
  `SAVE ...`.

### Lo que se ve por la UART

```
========================================
  APP LAUNCHER - Monitor 6502
========================================
  W/S=Mover  A/D=Pagina  ENTER=Abrir
  BS=Atras  Q=Salir
  Carpeta: /JUEGOS
----------------------------------------
     1: ..           <DIR>
     2: EXTRA        <DIR>
 >   3: DCANYON.BIN  (10334 bytes)
----------------------------------------
  Item 3/3
```

La UART muestra una ventana de 10 filas que se desplaza con la selección; el
HDMI muestra páginas de 16.

## 🧠 Detalles Técnicos

### Directorio

Con el monitor **v3.2.0 o posterior** (byte de versión `$BF8D` ≥ `$32`,
`rom_has_readdir()`), la carpeta actual se lee de una sola llamada a
`rom_fat_readdir_via_zp()`, que copia hasta 254 entradas de 16 bytes
directamente en `ents[]` (4 KB). El registro tiene el mismo formato que
`rom_fat_dirent_t`; el byte reservado guarda el tipo de archivo del launcher.
`order[]` reordena la lista con las carpetas primero, sin mover los registros.
En una subcarpeta (la ruta de `rom_fat_cwd()` no es `/`) se añade delante la
entrada `..`.

- **Entrar en una carpeta**: `rom_fat_cd(nombre)` y se relee la carpeta.
- **Subir** (`..`, Backspace o K6): `rom_fat_cd("..")`; al volver queda
  seleccionada la carpeta de la que se venía.
- **Lanzar**: `rom_mfs_open` y el cargador trabajan en la carpeta actual, y la
  app empieza en esa carpeta (sus `.DAT` se guardan ahí).

Con un monitor anterior se usa `rom_mfs_list_via_zp()` (los 16 primeros
archivos, sin carpetas). La ROM devuelve los nombres truncados a 11
caracteres en los dos casos.

### Carga y ejecución

El cargador ([`src/loader.s`](src/loader.s)) se copia a `$7F00`, porque la app
sobrescribe al launcher en `$0800`. Lee el archivo en bloques de 256 bytes y
avanza la barra de la fila 26.

Desde el monitor v2.9.0 la ROM tiene su stack por debajo de `$0800` (`$0780-$07FF` desde la v3.0.0), así que la app
se lee de corrido en `$0800-$7EFF` (hasta 30.464 bytes).

> ⚠️ Una app que llame a la ROM API no debe escribir en `$0200-$07FF`
> (variables y stack del monitor).

Antes de saltar a la app se deja el vídeo como al encender (tilemap, fuente,
sprites y paletas), para que no herede nada del menú.

### Mapa de memoria

| Rango | Uso |
|-------|-----|
| `$0028-$007F` | Página cero del launcher (el monitor usa `$02-$27`) |
| `$0200-$07FF` | Variables y stack del monitor (**no usar**) |
| `$0800-$7DFF` | Código, datos y BSS (máximo 30.208 bytes; hoy 16.693 + 4.651 de BSS, con 4 KB para las entradas de la carpeta) |
| `$7E00-$7EFF` | Stack CC65 del launcher |
| `$7F00-$7FFF` | Cargador |
| `$BE40` / `$BF00` | Vídeo en ROM / ROM API |

`startup.s` avisa por UART y vuelve al monitor si el monitor es anterior a la
v2.9.0 (su puntero de stack en `$0E-$0F` apunta a `$3E00-$3FFF`) o si el
hardware es de 16 KB.

### Menú HDMI

Pantalla de 40×30 celdas; se usan las filas 1-28 por el overscan.

| Filas | Contenido |
|-------|-----------|
| 2-4 | Logo |
| 6 | `MONITOR 6502  TANG NANO 9K` |
| 7 | Carpeta actual (`/JUEGOS`), con monitor v3.2.0+ |
| 8-25 | Paneles: lista (columnas 1-24) y detalle (26-38) |
| 26-28 | Ayuda de teclas (la fila 26 es también la barra de carga) |

La lista muestra una **página de 16 entradas** (filas 9-24): marca `>`, número
(1-255), nombre y tamaño, o `<DIR>` en las carpetas. Con 8 entradas o menos se
deja una fila libre entre ellas. El panel de detalle muestra arriba `N x/y`
(entrada seleccionada / total) y abajo `PAG x/y`. Al bajar de la última fila
de una página, o con A/D, K3/K4 y DERECHA, se dibuja la página nueva entera; si
no, solo cambian las dos filas afectadas.

| Tiles | Contenido |
|-------|-----------|
| `$00-$07`, `$C0-$FF` | Logo (24×3) |
| `$08-$14` | Marcos y barra |
| `$20-$7F` | Fuente del core (fondo transparente) |
| `$80-$BF` | Fuente opaca con sombra, para los paneles |

| Paleta | Color 1 | Color 2 | Color 3 | Uso |
|--------|---------|---------|---------|-----|
| 0 | panel | sombra | azul grisáceo | texto secundario |
| 1 | panel | azul | hielo | logo, marcos y barras |
| 2 | panel | sombra | blanco | texto |
| 3 | ámbar | ámbar | `BG_COLOR` | fila seleccionada |

La entrada 15 (paleta 3, color 3) es también `BG_COLOR`; por eso la selección
usa tinta del color del fondo sobre relleno claro. Las paletas sobreviven al
reset: `video_init()` carga las 32 entradas.

#### Iconos por tipo de archivo

El panel de detalle muestra un icono de 16×16 (al doble) según la extensión:

| Extensión | Icono | Color | Encima | ¿Se ejecuta? |
|-----------|-------|-------|--------|:------------:|
| `.BIN` | chip | verde | inicial | sí |
| sin extensión | chip | magenta | inicial | sí |
| `.TXT` | hoja con renglones | azul | — | no |
| `.DAT` | cilindro | azul | — | no |
| `.INI`, `.CFG` | engranaje | ámbar | — | no |
| `.SID` | nota | ámbar | — | no |
| otra | hoja en blanco | gris | `?` | no |
| carpeta y `..` | carpeta | amarillo | — | se entra |

Los archivos que no son programas se listan, pero el panel dice `NO ES APP` y
ENTER solo muestra `NO EJECUTABLE`: cargarlos en `$0800` colgaría la placa. En
una carpeta el panel dice `CARPETA` / `ENTRAR`, y en `..`, `SUBIR` / `VOLVER`.

Solo hay un icono en pantalla, así que todos usan la paleta de sprite 0, que
se recarga con los colores del tipo. Los 4 patrones del icono (2-5) y el de la
letra (6) se cargan al cambiar la selección; la paleta 3 es la de las
estrellas y la letra.

Para cambiar los gráficos, editar `tools/gen_gfx.mjs` y ejecutar
`node tools/gen_gfx.mjs`. Compilar no requiere Node.

### Ruido en el audio

El módulo QYF-TM1638 inyecta ruido en el audio, y **escala con la cantidad de
segmentos encendidos**: más caracteres en el display, más ruido. El ruido viene
de la corriente de los segmentos, **no** de la velocidad de conmutación.

Medidas, y qué funcionó:

| Medida | Resultado |
|--------|-----------|
| Aislamiento de pines (el driver solo toca CLK/DIO/STB) | ✅ necesario |
| Subir `timing_delay` de 8 a 20 | ❌ mismo ruido, display más lento |
| **Apagar el display** (`tm1638_display_off()`) | ✅ **elimina el ruido** |

Por eso el botón **IZQUIERDA** del joystick alterna el display. La librería
expone `tm1638_display_off()` / `tm1638_display_on()`, que mandan el comando
`0x80` (Display OFF real; `set_brightness(0)` NO apaga, solo baja al mínimo).

### Joystick Atari (DB9)

En el Puerto 1, bits 3-7 (los 0-2 son del TM1638):

| Señal | Bit | Máscara |
|-------|-----|---------|
| right | 3 | `0x08` |
| left | 4 | `0x10` |
| down | 5 | `0x20` |
| up | 6 | `0x40` |
| fire | 7 | `0x80` |

Activo por nivel bajo (0 = pulsado), requiere pull-ups en el FPGA.

> ⚠️ **El registro `$C002` se reescribe en cada vuelta del bucle.** El TM1638
> también escribe ese registro para alternar el bit DIO, y si el FPGA no
> devuelve por lectura lo escrito (registro write-only), su read-modify-write
> pisa la configuración del joystick y deja de responder a los pocos segundos.
> Llamar `joy_init()` antes de cada `joy_read()` resuelve esto.

Las direcciones y FIRE usan **flanco**: un FIRE mantenido al arrancar no lanza
nada.

## 🛠️ Hardware Requerido

- **Tang Nano 9K** con Monitor 6502 **v2.9.0 o posterior** (v3.2.0 o posterior para carpetas y más de 16 entradas) y bitstream de **32 KB de RAM**
- **SD Card** para almacenar las aplicaciones
- **Display TM1638** (8 dígitos + 16 teclas) conectado al puerto `0xC000`
- **Joystick Atari (DB9)** en el Puerto 1, bits 3-7
- **Cable UART** para terminal serial
- **Salida HDMI** (core de vídeo) para el menú

## ⚠️ Notas

- La SD es FAT16/FAT32 desde el monitor v3.0.0 (MicroFS hasta la v2.9.2): se prepara en el PC
- Los binarios deben ser ejecutables desde `$0800` (formato estándar del monitor)
- `romapi.h` es copia exacta del repositorio del monitor
- Máximo **254 entradas por carpeta** con el monitor v3.2.0+ (si hay más, no se ven); **16** con un monitor anterior, que es el límite de `mfs_list`
- Para agregar más librerías, ver `include/romapi.h` para la ROM API
- El driver TM1638 **no se copia** en este proyecto: se referencia desde
  `D:\Proyectos\libs\tm1638-6502-cc65` (ver sección Librería TM1638)

## 📜 Historial de cambios

| Fecha | Cambio |
|-------|--------|
| 2026-11-29 | **Carpetas y más de 16 entradas** (con monitor v3.2.0+): lista hasta 254 entradas por carpeta en páginas de 16, entra y sale de carpetas (`..`, Backspace, K6), muestra la ruta, icono de carpeta, teclas de página (A/D, K3/K4, DERECHA). Con un monitor anterior funciona como antes |
| 2026-11-28 | Icono por tipo de archivo; los que no son programas no se ejecutan |
| 2026-11-28 | Requiere el monitor v2.9.0 y usa la RAM como un solo bloque |
| 2026-11-24 | Vídeo de la ROM, apps de hasta 29 KB y menú nuevo |
| 2026-10-21 | El monitor no relanza el launcher al salir |
| 2026-10-07 | Soporte de joystick |
| 2026-10-06 | Salida por HDMI |
