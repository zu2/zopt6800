	.export Rel
	.export Cond
	.export Back
	.export Entry
	.export ToLock
        JMP A  ; forward
Rel:    bra A
Cond:   beq A
        jsr A
        nop
A: B:   ; alias
        jmp Middle
        .byte 0
Middle: jmp End
        .byte 0
End:    rts
Back:   jmp B
Entry:  jmp Loop
        .byte 0
Loop:   jmp Loop
X1:     jmp X2
        .byte 0
X2:     jmp X1
ToLock: jmp Lock
;@opt off
Lock:   jmp A
;@opt on
        jmp Ind
        .byte 0
Ind:    jmp A,x
