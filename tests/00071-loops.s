L1:	ldab _n
L2:	decb
	bne L2
	deca
	bne L1
	rts

	beq L4
L3:	inca
L4:	decb
	bne L3
	rts
