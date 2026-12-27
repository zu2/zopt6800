; TST without a register holding the memory byte.
	tst value
	bne L1
	ldaa value
	jne fail
L1:	rts

	tst value
	bpl L2
	ldaa value
	jpl fail
L2:	rts

; CMP: restrict the memory operand on the fallthrough edge.
	ldaa #127
	cmpa value
	bcc L3
	ldab value
	bitb #128
	jeq fail
L3:	rts

	ldaa #0
	cmpa value
	ble L4
	ldab value
	jpl fail
L4:	rts

; CMP: restrict the memory operand on the taken edge.
	ldaa #127
	cmpa value
	bcs L10
	rts
L10:	ldab value
	jpl fail
	rts

; BIT: restrict the memory operand.
	ldaa #128
	bita value
	beq L5
	ldab value
	jpl fail
L5:	rts

	ldaa #128
	bita value
	bne L6
	ldab value
	jmi fail
L6:	rts

; CPX compares the high byte for signed branches.
	ldx #0
	cpx ptr
	bge L7
	ldab ptr
	jmi fail
L7:	rts

; The low byte is not restricted by the high-byte comparison.
	ldx #0
	cpx ptr
	bge L8
	ldab ptr+1
	jmi unknown
L8:	rts

; Numeric absolute addresses are not tracked.
	tst $8000
	bne L9
	ldaa $8000
	jne unknown
L9:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
