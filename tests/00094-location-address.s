	beq	L1
	ldab	@foo+1
	tba
	bra	L2
L1:
	ldab	1+foo
	aba
L2:
	ldab	foo+1
	inca
	rts
