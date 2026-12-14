        .export L1
        ;@opt off
L1:     jmp L2

        ; comment
        ;@opt on
L2:     bra L1
L3:     ;@opt off
        nop ;@opt on
;@other
;@opt off
;@opt on
