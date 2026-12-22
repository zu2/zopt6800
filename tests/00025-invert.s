        ldx ptr
        cpx #0
        jne L1
        jmp End
L1:     jlt L2 ; test
        jmp End ; jump
L2:     beq L3
        jmp End
L3:     nop
        jeq L4
        jmp End,x
L4:     jeq L5
        jmp external
L5:     jeq L6
        jmp End ;@opt off
L6:     jeq L7
        ; comment
        jmp End
L7:     jeq L8
        jmp End
        .byte 0
L8:
;@opt off
        jeq L9
        jmp End
L9:     nop
;@opt on
End:    rts
