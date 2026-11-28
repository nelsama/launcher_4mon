; ============================================
; startup.s - Código de inicio para programas C
; ============================================
; Inicializa el runtime CC65 para programas cargados en RAM
; Se ejecuta desde $0800
; ============================================

.export _init
.export __STARTUP__ : absolute = 1

.import _main
.import __BSS_RUN__, __BSS_SIZE__
.importzp c_sp

; Variables temporales en zero page
.segment "ZEROPAGE"
ptr1:       .res 2
ptr2:       .res 2
count:      .res 2

.segment "STARTUP"

_init:
    ; Deshabilitar interrupciones durante init
    sei
    cld
    
    ; Inicializar stack pointer del 6502
    ldx #$FF
    txs
    
    ; Hace falta el monitor v2.9.0 o posterior: los anteriores tienen su
    ; stack de CC65 (puntero en $0E-$0F) en $3E00-$3FFF, en medio de la RAM
    ; que usan el launcher y las apps. Desde la v2.9.0 esta en $0660-$07FF.
    lda $0F
    cmp #$3E
    bcc @newmon
    lda #<oldmon_msg
    ldx #>oldmon_msg
    jmp @fail
@newmon:
    ; El launcher necesita RAM en $4000-$7FFF (stack y cargador). Comprobar
    ; que existe y que no es un reflejo de $3E00 (hardware de 16 KB). $7E00
    ; es el stack, todavia sin usar; $3E00 se restaura si era un reflejo.
    ldx $3E00
    txa
    eor #$FF
    sta $7E00
    cmp $7E00
    bne @noram
    cpx $3E00
    beq @ram
    stx $3E00
@noram:
    lda #<noram_msg
    ldx #>noram_msg
@fail:
    jsr $BF1E               ; rom_uart_puts
    lda #1
    sta $C004               ; no relanzar BOOT.INI
    jmp $8000
@ram:
    ; Stack de CC65 en $7E00-$7EFF: el primer push escribe en $7EFF
    lda #<$7F00
    sta c_sp
    lda #>$7F00
    sta c_sp+1
    
    ; Inicializar BSS a ceros
    jsr zerobss
    
    ; Llamar a main
    jsr _main
    
    ; Si main retorna, saltar al monitor en ROM
    jmp $8000

noram_msg:
    .byte 13, 10, "El launcher necesita 32 KB de RAM", 13, 10, 0

oldmon_msg:
    .byte 13, 10, "El launcher necesita el monitor v2.9.0 o posterior", 13, 10, 0

; ============================================
; zerobss - Inicializa BSS a ceros
; ============================================
zerobss:
    ; Si BSS_SIZE es 0, no hay nada que hacer
    lda #<__BSS_SIZE__
    ora #>__BSS_SIZE__
    beq @done
    
    ; Inicializar puntero al inicio de BSS
    lda #<__BSS_RUN__
    sta ptr1
    lda #>__BSS_RUN__
    sta ptr1+1
    
    ; Contador de bytes
    lda #<__BSS_SIZE__
    sta count
    lda #>__BSS_SIZE__
    sta count+1
    
    ; Llenar con ceros
    ldy #0
@loop:
    lda #0              ; A se usa abajo para el contador
    sta (ptr1),y
    
    ; Incrementar puntero
    inc ptr1
    bne @skip
    inc ptr1+1
@skip:
    
    ; Decrementar contador
    lda count
    bne @dec_low
    dec count+1
@dec_low:
    dec count
    
    ; Verificar si terminamos
    lda count
    ora count+1
    bne @loop
    
@done:
    rts
