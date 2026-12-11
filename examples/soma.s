; sem .org: o endereco vem do a2asm
        .segment "CODE"
start:  clc
        lda #$12
        adc #$30
        sta $0300        ; resultado
        cmp #$42
        beq ok
fail:   jmp fail
ok:     jmp ok
