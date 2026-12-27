        ldx 0,x
        cpx #0
        cpx #0
        jne L1
        stx ptr ; save
        cpx #0 ; check
        ldx ptr
        ; comment
        cpx #0
        tpa
        psha
        ldx ptr

        cpx #0
        tpa
        ldx ptr
L1:     cpx #0
        ldx ptr
        .byte 0
        cpx #0
        tpa
        psha
        ldx ptr
        cpx #1
        ldx ptr
        cpx 0
        ldx ptr
        inx
        cpx #0
        tpa
        ldx ptr
        cpx #0 ;@opt off
;@opt off
        stx ptr
        cpx #0
;@opt on
        ldx ,x
        cpx #0
        tpa
        ldx ptr
