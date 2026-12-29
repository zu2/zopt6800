	.export Test2
	.export Test3
	.export Test4
	.export Test5
	ldaa #3
	cmpa #4
	jeq L1
	ldab #7
L1:	nop
	cmpb #7
	jne L2
	ldaa #5
L2:	rts

Test2:
	cmpa #12
	ins
	beq L3
	rts
L3:	rts

Test3:
	cmpb #9
	jne external
	rts

Test4:
	cmpa #6
	beq L4
L4:	rts

Test5:
	ldaa #2
L5:	deca
	bne L5
	rts
