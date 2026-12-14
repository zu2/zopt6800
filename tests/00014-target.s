        .export L10
L1:     jne L10
L10: l1: bra L1
        jmp l1
        export L1
value   equ 1
        .export value
        jmp value
        jsr L1
        bsr L1
        jmp L1,x
        jmp L1+1
        jmp external
