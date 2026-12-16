	beq L1
	inca
	bra L2
L1:	deca
L2:	bne L2
	beq L3
L3:	rts
L4:	bra L4
