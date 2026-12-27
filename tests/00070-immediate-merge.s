	ldaa #1
	tstb
	beq L1
	staa _x
L1:
	ldaa #2
	staa _y
	rts

	ldaa #1
	tstb
	beq L2
	inca
L2:
	psha
	ldaa #2
	staa _y
	rts
