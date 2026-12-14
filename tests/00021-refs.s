        bra L1
        jne L1
        jmp L1
        jsr Func
        bsr Sub
        ldx #Table
        ldab #<Lo
        ldaa #>Hi
        staa Patch+1
        jmp Offset,x
        .word A1,A2+2
Alias   equ Base-1
        jmp Expr+1
        .word Other + 2
        .ascii /Unused/
        .byte 'U',$AB,0xCD ; Unused
L1: L10: Func: Sub: Table:
Lo: Hi: Patch: Offset: x:
A1: A2: Base: Expr: Other:
Unused: U: AB: xCD: rts
