	.export Loop
        ldab value
        tstb
        jne L1
        clra
L1:     adca #0
        anda #1
        tsta ; check
        jeq L2
        clrb
L2:     lsra
        psha
        stab value
        tstb
        bne L3
        rolb
L3:     sec
        ldaa value
        tsta
        jsr func
        ldab value
        tstb
        rts
Loop:   ldab value
        tstb
Again:  bne Again
        clra
        eorb #1
        tstb
        jmp L4
        .byte 0
L4:     clra
