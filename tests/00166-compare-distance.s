; The operands and CCR survive INS.
	cmpa #5
	ins
	bne L1
	ldaa #5
	staa result
L1:	rts

	cmpb #6
	nop
	bne L2
	ldab #6
	stab result
L2:	rts

	cba
	ins
	bne L3
	tab
	stab result
L3:	rts

; Compare against a memory byte.
	ldaa #127
	cmpa value
	ins
	bcc L4
	ldab value
	jpl fail
L4:	rts

; CPX: equality and signed high-byte comparison.
	cpx #$1234
	ins
	bne L5
	ldx #$1234
	stx result
L5:	rts

	ldx #0
	cpx ptr
	ins
	bge L6
	ldab ptr
	jmi fail
L6:	rts

; BIT: Z and N describe the original operands.
	ldaa #128
	bita value
	ins
	beq L7
	ldab value
	jpl fail
L7:	rts

	bitb #128
	nop
	bpl L8
	tstb
	jpl fail
L8:	rts

; A second branch still refers to the comparison.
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
