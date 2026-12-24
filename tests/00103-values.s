	ldaa	foo
	tab
	staa	bar
	beq	L1
	incb
L1:
	nop
	tab
L2:
	stab	tmp
	inca
	bne	L2
	rts
