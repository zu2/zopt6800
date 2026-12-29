	.export Test2
	.export Test3
	ldab #2
	clra
	stab 1,x
	staa 0,x
	ldab #3
	clra
	stab 3,x
	staa 2,x

	clrb
	pshb
	clrb
	adca #0

	clra
	psha
	sec
	clra
	adcb #0

	clrb
	pshb
	ldaa value
	clrb
	beq L1
	inca
L1:
	rts

Test2:
	clra
	tst 0,x
	beq L2
	inca
L2:
	psha
	clra
	rts

Test3:
	clra
	ldaa #0
	clrb
	rts
