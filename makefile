# ============================================================================
# Makefile - App Launcher para Monitor 6502
# ============================================================================
# Uso:
#   make        - Compilar el programa
#   make clean  - Limpiar archivos generados
#   make info   - Ver tamaño del binario
#   make map    - Ver mapa de memoria
# ============================================================================

# Fuerza cmd.exe como shell en Windows (funciona desde PowerShell, CMD o Git Bash)
ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
endif

# Configuración CC65 - Ajustar ruta si es necesario
CC65_HOME = D:\cc65

# Herramientas
CC = cl65
CA65 = $(CC65_HOME)\bin\ca65.exe
LD = $(CC65_HOME)\bin\ld65.exe

# Directorios
SRC_DIR = src
CONFIG_DIR = config
BUILD_DIR = build
OUTPUT_DIR = output

# Libreria TM1638: repositorio externo referenciado, NO copiado.
# Comparte el codigo con otros proyectos; se actualiza con 'git pull'.
# Ajustar aqui si la libreria cambia de ubicacion.
TM1638_DIR = D:\Proyectos\libs\tm1638-6502-cc65

# Video: rutinas de la ROM del monitor (v2.8.0+), macros rom_vc_* de romapi.h.
# No se enlaza ninguna libreria.

# Configuración del linker
LD_CONFIG = $(CONFIG_DIR)\programa.cfg

# ============================================
# LIBRERÍAS (agregar más aquí)
# ============================================

# Parametro de timing del driver TM1638: pausa entre flancos de CLK/DIO/STB.
# Con 0 (valor por defecto de la libreria) la conmutacion es muy rapida y puede
# inyectar ruido en senales que compartan el byte del puerto. La libreria lo
# protege con #ifndef para que cada proyecto lo sobrescriba sin editarla.
# Ver docs/PIN_ISOLATION_AND_NOISE.md en la libreria.
#
# Se probo subirlo a 20 para reducir ruido en el audio: NO sirvio, el ruido
# sonaba igual y el display quedo lento. El ruido lo causa la corriente de los
# segmentos, no la velocidad de conmutacion; se resuelve con el boton LEFT del
# joystick (tm1638_display_off/on). Se deja en 8.
TM1638_TIMING_DELAY = 8

# Nombre del programa
PROGRAM_NAME = LAUNCHER

# Archivos de salida
PROGRAM = $(OUTPUT_DIR)\$(PROGRAM_NAME).bin
MAP_FILE = $(OUTPUT_DIR)\$(PROGRAM_NAME).map

# Archivos fuente
C_SOURCES = $(SRC_DIR)\main.c $(SRC_DIR)\joy.c $(SRC_DIR)\gfx.c $(TM1638_DIR)\src\tm1638.c
ASM_SOURCES = $(SRC_DIR)\startup.s $(SRC_DIR)\loader.s

# Archivos objeto
C_OBJECTS = $(BUILD_DIR)\main.o $(BUILD_DIR)\joy.o $(BUILD_DIR)\gfx.o $(BUILD_DIR)\tm1638.o
ASM_OBJECTS = $(BUILD_DIR)\startup.o $(BUILD_DIR)\loader.o

OBJECTS = $(ASM_OBJECTS) $(C_OBJECTS)

# Flags del compilador C
# El orden de -I importa: $(TM1638_DIR)\include va ANTES de include para que
# "tm1638.h" resuelva al header real de la libreria. El include\tm1638.h del
# proyecto es solo un puente para el codigo de la aplicacion (y se omite al
# compilar). Si se invirtiera el orden, CC65 encuentra el puente primero y
# falla: las guardas !="headers de distinto nombre" cortan la busqueda y el
# header real nunca se incluye.
#
# -Or = optimiza y usa registros; -Cl = variables locales estaticas (el codigo
#       no es reentrante ni recursivo): binario mas pequeno y rapido.
CFLAGS = -t none -Or -Cl --cpu 6502 -I $(SRC_DIR) -I $(TM1638_DIR)\include -I include -Dtiming_delay=$(TM1638_TIMING_DELAY)

# Flags del ensamblador
ASFLAGS = -t none --cpu 6502

# Flags del linker
LDFLAGS = -C $(LD_CONFIG) -m $(MAP_FILE)

# ============================================================================
# REGLAS PRINCIPALES
# ============================================================================

all: dirs $(PROGRAM)
	@echo.
	@echo ========================================
	@echo Programa generado: $(PROGRAM)
	@for %%I in ($(PROGRAM)) do @echo Tamano: %%~zI bytes
	@echo ========================================
	@echo Para usar:
	@echo   1. Copiar a SD como $(PROGRAM_NAME)
	@echo   2. En el monitor:
	@echo      LOAD $(PROGRAM_NAME) 0800
	@echo      R 0800
	@echo ========================================

dirs:
	@if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
	@if not exist "$(OUTPUT_DIR)" mkdir "$(OUTPUT_DIR)"

# Compilar C
# main.c incluye "tm1638.h", que se resuelve al header de la libreria externa
# (ver orden de -I). Por eso main.o depende tambien de ese header: sin esta
# dependencia, un 'git pull' en la libreria no recompilaria main.o y quedaria
# con declaraciones viejas.
$(BUILD_DIR)\main.o: $(SRC_DIR)\main.c $(TM1638_DIR)\include\tm1638.h $(SRC_DIR)\joy.h $(SRC_DIR)\gfx.h include\romapi.h
	$(CC) -c $(CFLAGS) -o $@ $<

$(BUILD_DIR)\joy.o: $(SRC_DIR)\joy.c $(SRC_DIR)\joy.h
	$(CC) -c $(CFLAGS) -o $@ $(SRC_DIR)\joy.c

$(BUILD_DIR)\tm1638.o: $(TM1638_DIR)\src\tm1638.c $(TM1638_DIR)\include\tm1638.h
	$(CC) -c $(CFLAGS) -o $@ $(TM1638_DIR)\src\tm1638.c

# Ensamblar
$(BUILD_DIR)\startup.o: $(SRC_DIR)\startup.s
	$(CA65) $(ASFLAGS) -o $@ $<

$(BUILD_DIR)\loader.o: $(SRC_DIR)\loader.s
	$(CA65) $(ASFLAGS) -o $@ $<

$(BUILD_DIR)\gfx.o: $(SRC_DIR)\gfx.c $(SRC_DIR)\gfx.h
	$(CC) -c $(CFLAGS) -o $@ $(SRC_DIR)\gfx.c

# Linkar
$(PROGRAM): $(OBJECTS) $(LD_CONFIG)
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS) $(CC65_HOME)\lib\none.lib


# ============================================================================
# UTILIDADES
# ============================================================================

info:
	@echo ========================================
	@echo Informacion del programa
	@echo ========================================
	@if exist $(PROGRAM) (for %%I in ($(PROGRAM)) do @echo Tamano: %%~zI bytes) else @echo Error: Programa no compilado

map:
	@if exist $(MAP_FILE) (type $(MAP_FILE)) else @echo Error: Archivo de mapa no encontrado. Compilar primero.

clean:
	@if exist $(BUILD_DIR) rmdir /s /q $(BUILD_DIR)
	@if exist $(OUTPUT_DIR) rmdir /s /q $(OUTPUT_DIR)
	@echo Limpieza completa

# ============================================================================
# AYUDA
# ============================================================================

help:
	@echo Uso del makefile:
	@echo   make        - Compilar el programa
	@echo   make clean  - Limpiar archivos generados
	@echo   make info   - Ver informacion del binario
	@echo   make map    - Ver mapa de memoria

.PHONY: all dirs clean info map help
