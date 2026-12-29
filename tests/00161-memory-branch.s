	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
; TST without a register holding the memory byte.
	tst value
	bne L1
	ldaa value
	jne fail
L1:	rts

Test2:
	tst value
	bpl L2
	ldaa value
	jpl fail
L2:	rts

; CMP: restrict the memory operand on the fallthrough edge.
Test3:
	ldaa #127
	cmpa value
	bcc L3
	ldab value
	bitb #128
	jeq fail
L3:	rts

Test4:
	ldaa #0
	cmpa value
	ble L4
	ldab value
	jpl fail
L4:	rts

; CMP: restrict the memory operand on the taken edge.
Test5:
	ldaa #127
	cmpa value
	bcs L10
	rts
L10:	ldab value
	jpl fail
	rts

; BIT: restrict the memory operand.
Test6:
	ldaa #128
	bita value
	beq L5
	ldab value
	jpl fail
L5:	rts

Test7:
	ldaa #128
	bita value
	bne L6
	ldab value
	jmi fail
L6:	rts

; CPX compares the high byte for signed branches.
Test8:
	ldx #0
	cpx ptr
	bge L7
	ldab ptr
	jmi fail
L7:	rts

; The low byte is not restricted by the high-byte comparison.
Test9:
	ldx #0
	cpx ptr
	bge L8
	ldab ptr+1
	jmi unknown
L8:	rts

; Numeric absolute addresses are not tracked.
Test10:
	tst $8000
	bne L9
	ldaa $8000
	jne unknown
L9:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
