        JMP A  ; forward
        bra A
        beq A
        jsr A
        nop
A: B:   ; alias
        jmp Middle
        nop
Middle: jmp End
        nop
End:    rts
        jmp B
        jmp Loop
        nop
Loop:   jmp Loop
X1:     jmp X2
        nop
X2:     jmp X1
        jmp Lock
;@opt off
Lock:   jmp A
;@opt on
        jmp Ind
        nop
Ind:    jmp A,x
