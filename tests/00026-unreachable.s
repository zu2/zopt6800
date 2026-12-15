	.export Test
        jmp Ret
        clrb
        clra
Ret:    rts
        rts
Test:   jeq Next
        jmp End
        jmp Ret
Next:   bra End
        nop ; dead
        nop
End:    rti
        nop
        .byte 0
        nop
        rts
        ; comment
        nop
        rts

        nop
        rts
        nop ;@opt off
;@opt off
        rts
        nop
;@opt on
        jsr Ret
        nop
        jmp 0,x
        rts
