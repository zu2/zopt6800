	beq	L1
	ldab	#<foo+1
	tba
	bra	L2
L1:
	ldab	#<1+foo
	aba
L2:
	ldab	#<foo+1
	inca
	rts

	cmpa	@foo+1
	jne	L3
	cmpa	1+foo
L3:
	rts

	cmpb	#>foo
	jcs	L4
	subb	#>foo+0
	stab	bar
L4:
	clrb
	rts

	ldx	#foo+8/2
	stx	ptr
	ldx	#foo+8/2
	stx	ptr2
	rts

	ldaa	#<foo
	staa	lo
	ldaa	#>foo
	staa	hi
	rts
