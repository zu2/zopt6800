        lda $ff
        ldaa 256
        ldaa @bp+1
        jsr @12
        ldx #0
        tsta
        cpx #0
        adcb #0
        bsr L1
        jmp L1
        bhs L1
        jlo L1
        jgt L1
L1:     rts
