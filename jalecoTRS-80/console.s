.export __STARTUP__ : absolute = 1
.export _pad, _frame, _draw_row
.import _main, _row_buffer, _draw_y, copydata
.importzp sp
.segment "HEADER"
.ifdef MIDWAY
.byte "NES", $1a, 4, 1, $40, 0 ; 64 KiB MMC3, banked Midway UI text
.elseif .defined(TREK)
.byte "NES", $1a, 2, 1, $40, 0 ; MMC3 with 8 KiB of work RAM
.else
.byte "NES", $1a, 2, 1, 0, 0
.endif
.res 8,0
.segment "CHARS"
.ifdef TREK
.incbin "trek.chr"
.else
.incbin "font.chr"
.endif
.segment "VECTORS"
.ifdef TREK
.import trek_reset
.addr ignore, trek_reset, ignore
.export reset
.else
.addr ignore, reset, ignore
.endif
.segment "STARTUP"
reset:
    sei
    cld
    ldx #$ff
    txs
    inx
    stx $2000
    stx $2001
    stx $4010
    lda #$40
    sta $4017
    bit $2002
    jsr _frame
    lda #0
clear_ram:
    sta $000,x
    sta $200,x
    sta $300,x
    sta $400,x
    sta $500,x
    sta $600,x
    sta $700,x
    inx
    bne clear_ram
    jsr _frame
    lda #8
    sta sp+1
    jsr copydata
    lda #$20
    sta $2006
    lda #0
    sta $2006
    ldx #0
    ldy #4
clear_nt:
    sta $2007
    inx
    bne clear_nt
    dey
    bne clear_nt
    lda #$3f
    sta $2006
    lda #0
    sta $2006
    lda #$0f
    sta $2007
    lda #$30
    sta $2007
    jsr scroll
    lda #$0a
    sta $2001
    jmp _main
ignore:
    rti
.segment "CODE"
_frame:
    bit $2002
    bpl _frame
    rts
scroll:
    lda #0
    sta $2005
    sta $2005
    rts
_draw_row:
    lda _draw_y
    lsr
    lsr
    lsr
    ora #$20
    sta $2006
    lda _draw_y
    asl
    asl
    asl
    asl
    asl
    sta $2006
    ldx #0
copy_row:
    lda _row_buffer,x
    sta $2007
    inx
    cpx #32
    bne copy_row
    jmp scroll
_pad:
    lda #1
    sta $4016
    lsr
    sta $4016
    ldx #8
read_bit:
    pha
    lda $4016
    lsr
    pla
    ror
    dex
    bne read_bit
    ldx #0
    rts
