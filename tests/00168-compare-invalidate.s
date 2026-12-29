	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
; Reloading the same operand does not change A. C survives LDAA.
	ldaa value
	cmpa #127
	ldaa value
	bcc L9
	jmi fail
	staa result
L9:	rts

; PULA changes the compared accumulator, not CCR.
Test2:
	cmpa #5
	pula
	bne L1
	ldaa #5
	staa result
L1:	rts

Test3:
	cba
	pulb
	bne L2
	tab
	stab result
L2:	rts

; A store changes the memory operand, but not C.
Test4:
	ldaa #127
	cmpa value
	stab value
	bcc L3
	ldab value
	jpl unknown
L3:	rts

; Indexed operands depend on X.
Test5:
	ldaa #127
	cmpa 0,x
	inx
	bcc L4
	ldab 0,x
	jpl unknown
L4:	rts

; INS releases the indexed stack byte.
Test6:
	tsx
	ldaa #127
	cmpa 0,x
	ins
	bcc L5
	ldab 0,x
	jpl unknown
L5:	rts

; CPX compares the old X, not X after INX.
Test7:
	cpx #$0100
	inx
	blt L6
	cpx #0
	jmi unknown
L6:	rts

; BIT must not restrict the new A after PULA.
Test8:
	bita #128
	pula
	bpl L7
	tsta
	jpl unknown
L7:	rts

; CPX reads two memory bytes.
Test9:
	ldx #$1234
	cpx ptr
	stab ptr+1
	bne L8
	ldx ptr
	stx result
L8:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
