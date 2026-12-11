; Exemplo: imprime texto via COUT do Monitor.  a2asm examples/ola.s 6000 && a2run examples/ola.bin 6000 enhanced "CALL 24576" 3
        .org $6000
COUT    = $FDED
start:  ldx #0
loop:   lda msg,x
        beq done
        jsr COUT
        inx
        bne loop
done:   rts
msg:    .byte "OLA APPLE II",13,0
