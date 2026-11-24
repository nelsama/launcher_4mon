; ============================================================================
; loader.s - Cargador de aplicaciones en RAM alta ($7F00)
; ============================================================================
; El launcher vive en $0800 y la aplicacion lo sobrescribe, asi que el codigo
; que carga se copia antes a $7F00 (hardware de 32 KB).
;
; La ROM usa $3E00-$3FFF como stack mientras lee la SD. Esas dos paginas de la
; aplicacion se leen en $7D00-$7EFF y se copian a su sitio al final, cuando ya
; no se llama mas a la ROM. Por eso el programa puede llegar hasta $7CFF.
; ============================================================================

        .export _loader_install, _loader_run, _loader_clean
        .import __LOADER_LOAD__, __LOADER_RUN__

MFS_READ        = $BF09         ; $F0=buf, $F2=len -> A/X = leidos
MFS_CLOSE       = $BF0C
VC_CLEAR_VRAM   = $BE52
VC_CLEAR_BG     = $BE5B
VC_CLEAR_SPR    = $BE5E
VC_FILL_TILEMAP = $BE6A
VC_PUT_CELL     = $BEA6         ; $F0=fila, $F1=col, A=tile
PAL_PTR         = $D813
PAL_LO          = $D814
PAL_HI          = $D815

APP             = $0800
HOLE            = $3E           ; primera pagina del stack de la ROM
SHADOW          = $7D           ; donde se leen las dos paginas del hueco

BAR_COL         = 2             ; igual que LOAD_COL / LOAD_W / LOAD_ROW en main.c
BAR_W           = 36
BAR_ROW         = 26
BAR_TILE        = $14           ; T_BAR + 4

        .segment "ZEROPAGE"
pages:  .res 1                  ; paginas totales
page:   .res 1                  ; pagina destino
acc:    .res 1                  ; acumulador de la barra
bcol:   .res 1

        .segment "CODE"
; void loader_install(void)
_loader_install:
        ldx #0
@loop:  lda __LOADER_LOAD__,x
        sta __LOADER_RUN__,x
        inx
        bne @loop
        rts

        .segment "LOADER"
; void __fastcall__ loader_run(uint8_t paginas)   no retorna
; El archivo debe estar ya abierto con mfs_open.
_loader_run:
        sta pages
        lda #>APP
        sta page
        lda #0
        sta acc
        lda #BAR_COL
        sta bcol
next:   lda page
        cmp #HOLE
        bcc direct
        cmp #HOLE+2
        bcs direct
        adc #SHADOW-HOLE        ; C=0
direct: sta $F1
        lda #0
        sta $F0
        sta $F2
        lda #1
        sta $F3                 ; 256 bytes
        jsr MFS_READ
        lda acc                 ; barra: BAR_W celdas repartidas en 'pages'
        clc
        adc #BAR_W
bar:    cmp pages
        bcc bardone
        sbc pages               ; C=1
        pha
        lda bcol
        sta $F1
        inc bcol
        lda #BAR_ROW
        sta $F0
        lda #BAR_TILE
        jsr VC_PUT_CELL
        pla
        jmp bar
bardone:
        sta acc
        inc page
        lda page                ; quedan paginas?
        sec
        sbc #>APP
        cmp pages
        bcc next

        jsr MFS_CLOSE
        jsr _loader_clean
        lda page                ; copiar el hueco solo si la app llega a el
        cmp #HOLE+1
        bcc start
        ldx #0
@copy:  lda SHADOW*256,x
        sta HOLE*256,x
        lda page                ; segunda pagina, si tambien se cargo
        cmp #HOLE+2
        bcc @one
        lda SHADOW*256+256,x
        sta HOLE*256+256,x
@one:   inx
        bne @copy
start:  jsr APP
        jmp $8000               ; si la aplicacion retorna, al monitor

; void loader_clean(void)   deja el video como al encender
_loader_clean:
        jsr VC_CLEAR_BG
        jsr VC_CLEAR_SPR
        jsr VC_CLEAR_VRAM       ; repone la fuente y apaga los sprites
        lda #$20
        jsr VC_FILL_TILEMAP
        ldx #0
        stx PAL_PTR
@pal:   lda pal,x
        sta PAL_LO
        lda pal+1,x
        sta PAL_HI
        inx
        inx
        cpx #64
        bne @pal
        rts

; paletas del core al encender
pal:    .word $000,$00A,$0CF,$FFF, $000,$A62,$AAA,$FFF
        .word $000,$0A0,$060,$0F0, $000,$888,$840,$48C
        .word $000,$F80,$840,$000, $000,$00F,$0FF,$FFF
        .word $000,$F0F,$F00,$FFF, $000,$0F0,$F80,$FFF
        .assert * - _loader_run <= 256, error, "LOADER no cabe en una pagina"
