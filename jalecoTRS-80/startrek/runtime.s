; Build the OSI dialect of the 6502 interpreter, with cartridge monitor I/O.
.include "msbasic.s"
.import reset, _output, _choose, _answer, _prompt_line, _seed, _finish
.export trek_reset, _play, TOKEN_NAME_TABLE
.exportzp _executing := CURLIN
.segment "LISTING"
.byte 0                         ; NEWSTT reads the preceding end-of-line byte
listing:
.incbin "listing.bin"
.segment "BOOT"
trek_reset:
    sei
    ldx #$ff
    txs
    stx $e000                   ; disable mapper IRQs
    ldx #7
:   stx $8000                   ; select register, PRG and CHR mode 0
    lda initial_banks,x
    sta $8001
    dex
    bpl :-
    lda #1
    sta $a000                   ; horizontal nametable mirroring
    lda #$80
    sta $a001                   ; enable writable $6000-$7fff
    jmp reset
initial_banks:
    .byte 0,2,4,5,6,7           ; CHR banks, two 2 KiB and four 1 KiB
.ifdef MIDWAY
    .byte 0,5                   ; UI text at $8000 until BASIC starts
.else
    .byte 0,1                   ; first two 8 KiB PRG banks
.endif
.segment "HOOKS"
    jmp read_key
    jmp write_char
    rts                         ; OSI break check
    nop
    nop
    jmp finish
    jmp finish
.segment "BSS"
answer_index: .res 1
character: .res 1
.segment "CODE"
; Midway swaps the first 8 KiB of the BASIC listing for UI text only
; while control is in C. All executable code lives above that window.
.macro bank value
.ifdef MIDWAY
    lda #6
    sta $8000
    lda #value
    sta $8001
.endif
.endmacro
_play:
    bank 4
    ldx #$f8
    txs
    lda #$4c
    sta JMPADRS
    sta GOSTROUT
    lda #<STROUT
    sta GOSTROUT+1
    lda #>STROUT
    sta GOSTROUT+2
    lda #3
    sta DSCLEN
    lda #200
    sta Z17
    lda #180
    sta Z18
    ldx #GENERIC_CHRGET_END-GENERIC_CHRGET
:   lda GENERIC_CHRGET-1,x
    sta CHRGET-1,x
    dex
    bne :-
    lda _seed
    eor RNDSEED+1
    sta RNDSEED+1
    lda #<listing
    sta TXTTAB
    lda #>listing
    sta TXTTAB+1
    lda #0
    sta VARTAB
    sta MEMSIZ
    lda #$60
    sta VARTAB+1
    lda #$7d                    ; upper 768 bytes hold the bridge display
    sta MEMSIZ+1
    jsr STXTPT
    jsr CLEARC
    jmp NEWSTT
finish:
    bank 0
    jsr _finish
    jmp trek_reset

; The OSI monitor preserves X and Y across both entry points.
write_char:
    sta character
    txa
    pha
    tya
    pha
    bank 0
    lda character
    jsr _output
    bank 4
    pla
    tay
    pla
    tax
    lda character
    rts
.export _send_oam
_send_oam:
    lda #0
    sta $2003
    lda #2
    sta $4014
    rts

read_key:
    txa
    pha
    tya
    pha
    ldx answer_index
    bne deliver
    lda CURLIN
    sta _prompt_line
    lda CURLIN+1
    sta _prompt_line+1
    bank 0
    jsr _choose
    bank 4
    ldx #0
deliver:
    lda _answer,x
    beq carriage
    inc answer_index
    bne got_key
carriage:
    stx character
    lda #0
    sta answer_index
    lda #13
got_key:
    sta character
    pla
    tay
    pla
    tax
    lda character
    rts
