	ldaa #3
	cmpa #4
	jeq L1
	ldab #7
L1:	nop
	cmpb #7
	jne L2
	ldaa #5
L2:	rts

	cmpa #12
	ins
	beq L3
	rts
L3:	rts

	cmpb #9
	jne external
	rts

	cmpa #6
	beq L4
L4:	rts

	ldaa #2
L5:	deca
	bne L5
	rts
