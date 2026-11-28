# 🚀 APP LAUNCHER - Monitor 6502

**Lanzador de aplicaciones** para el **Monitor 6502** en Tang Nano 9K. Escanea la SD Card, lista los binarios disponibles y permite seleccionarlos y ejecutarlos. La salida va **simultáneamente** a la terminal serie (UART), al **display HDMI** (core de vídeo) y al **display TM1638**. La entrada acepta UART, joystick Atari y los botones del TM1638.

> **Compatibilidad:** requiere el **Monitor 6502 v2.9.0 o posterior** y el
> hardware de **32 KB de RAM**. Con un monitor anterior (stack en
> `$3E00-$3FFF`) el launcher lo avisa por UART y vuelve al monitor; para esos
> monitores, usar el commit `535f716` del launcher.

## 🎮 Controles

### UART (terminal serial)
| Tecla | Acción |
|-------|--------|
| `W` / `w` / `8` | Subir en la lista |
| `S` / `s` / `2` | Bajar en la lista |
| `ENTER` | Cargar y ejecutar selección |
| `Q` / `q` | Salir al monitor |

### Joystick Atari (DB9)
| Dirección / Botón | Acción |
|-------|--------|
| **Arriba** | Subir en la lista |
| **Abajo** | Bajar en la lista |
| **FIRE** | Cargar y ejecutar selección |
| **IZQUIERDA** | Encender/apagar el display del TM1638 |

El botón IZQUIERDA se añadió para **silenciar el ruido** que el módulo TM1638
inyecta en el audio: apagado, no circula corriente por los segmentos. No afecta
al resto de la entrada (UART y botones del TM1638 siguen funcionando).

### TM1638 Display
| Tecla | Acción |
|-------|--------|
| **Key 1 (S1)** | Subir en la lista |
| **Key 2 (S2)** | Bajar en la lista |
| **Key 8 (S8)** | Cargar y ejecutar selección |
| **Key 7 (S7)** | Salir al monitor |

El display TM1638 muestra el **nombre del archivo** seleccionado (8 caracteres).

## ✨ Características

- ✅ Escanea automáticamente la SD Card al iniciar
- ✅ Lista hasta **16 aplicaciones** (límite del caché de directorio del MFS)
- ✅ Navegación por **UART**, **joystick** y **TM1638** simultánea
- ✅ Los binarios se cargan en `$0800` y se ejecutan automáticamente
- ✅ Apps de hasta **30.464 bytes** (`$0800-$7EFF`) con barra de carga
- ✅ Vídeo con las rutinas de la ROM (`rom_vc_*`), sin enlazar librerías
- ✅ Si la app retorna, vuelve al monitor
- ✅ Display TM1638 se apaga al salir al monitor
- ✅ HDMI: lista completa, panel de detalle con icono por tipo de archivo, logo y fondo de estrellas animado
- ✅ Los archivos que no son programas (`.TXT`, `.DAT`, `.INI`...) se listan pero no se ejecutan
- ✅ Display TM1638 apagable con el joystick (elimina ruido en el audio)
- ✅ `romapi.h` sin modificar

## 📋 Flujo de Operación

```
Inicio → SD init → MFS mount → mfs_list → Menú interactivo
                                              ↓
                            Navegar (W/S, joystick, K1/K2)
                                              ↓
                      ENTER / FIRE / K8 → cargador en $7F00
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

## 🧠 Detalles Técnicos

### Directorio

Se lee con `rom_mfs_list_via_zp()`, corregida en el monitor v2.8.0. La ROM
devuelve los nombres truncados a 11 caracteres.

### Carga y ejecución

El cargador ([`src/loader.s`](src/loader.s)) se copia a `$7F00`, porque la app
sobrescribe al launcher en `$0800`. Lee el archivo en bloques de 256 bytes y
avanza la barra de la fila 26.

Desde el monitor v2.9.0 la ROM tiene su stack en `$0660-$07FF`, así que la app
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
| `$0800-$7DFF` | Código, datos y BSS (máximo 30.208 bytes; hoy 14.663 + 557 de BSS) |
| `$7E00-$7EFF` | Stack CC65 del launcher |
| `$7F00-$7FFF` | Cargador |
| `$BE40` / `$BF00` | Vídeo en ROM / ROM API |

`startup.s` avisa por UART y vuelve al monitor si el monitor es anterior a la
v2.9.0 (su puntero de stack en `$0E-$0F` apunta a `$3E00-$3FFF`) o si el
hardware es de 16 KB.

### Menú HDMI

Pantalla de 40×30 celdas; se usan las filas 1-28 por el overscan. Con 8 apps o
menos se deja una fila libre entre ellas.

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

Los archivos que no son programas se listan, pero el panel dice `NO ES APP` y
ENTER solo muestra `NO EJECUTABLE`: cargarlos en `$0800` colgaría la placa.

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

- **Tang Nano 9K** con Monitor 6502 **v2.9.0 o posterior** y bitstream de **32 KB de RAM**
- **SD Card** para almacenar las aplicaciones
- **Display TM1638** (8 dígitos + 16 teclas) conectado al puerto `0xC000`
- **Joystick Atari (DB9)** en el Puerto 1, bits 3-7
- **Cable UART** para terminal serial
- **Salida HDMI** (core de vídeo) para el menú

## ⚠️ Notas

- La SD debe estar formateada con **MFS** (MicroFS), el sistema de archivos del Monitor 6502
- Los binarios deben ser ejecutables desde `$0800` (formato estándar del monitor)
- `romapi.h` es copia exacta del repositorio del monitor
- Máximo **16 aplicaciones**: es el límite del caché de directorio del MFS
- Para agregar más librerías, ver `include/romapi.h` para la ROM API
- El driver TM1638 **no se copia** en este proyecto: se referencia desde
  `D:\Proyectos\libs\tm1638-6502-cc65` (ver sección Librería TM1638)
