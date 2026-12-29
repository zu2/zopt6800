	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
; The operands and CCR survive INS.
	cmpa #5
	ins
	bne L1
	ldaa #5
	staa result
L1:	rts

Test2:
	cmpb #6
	nop
	bne L2
	ldab #6
	stab result
L2:	rts

Test3:
	cba
	ins
	bne L3
	tab
	stab result
L3:	rts

; Compare against a memory byte.
Test4:
	ldaa #127
	cmpa value
	ins
	bcc L4
	ldab value
	jpl fail
L4:	rts

; CPX: equality and signed high-byte comparison.
Test5:
	cpx #$1234
	ins
	bne L5
	ldx #$1234
	stx result
L5:	rts

Test6:
	ldx #0
	cpx ptr
	ins
	bge L6
	ldab ptr
	jmi fail
L6:	rts

; BIT: Z and N describe the original operands.
Test7:
	ldaa #128
	bita value
	ins
	beq L7
	ldab value
	jpl fail
L7:	rts

Test8:
	bitb #128
	nop
	bpl L8
	tstb
	jpl fail
L8:	rts

; A second branch still refers to the comparison.
Test9:
	cmpa #10
	bcs L9
	beq L10
	rts
L9:	rts
L10:	ldaa #10
	staa result
	rts

fail:	staa error
	rts
