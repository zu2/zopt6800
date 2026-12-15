	.export Test
	.export Next
        jmp L2
L0:     bra L1
        ; comment

L1:     jne L3 ; branch
L2: L3: rts
Test:   beq L4
        .byte 0
L4:     jmp L4
Next:   bra L5
;@opt off
        jmp L5
L5:     nop
;@opt on
        bra L6 ;@opt off
L6:     bsr L7
L7:     rts
