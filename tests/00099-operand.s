	.export Test2
	.export Test3
	.export Test4
	.export Test5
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

Test2:
	cmpa	@foo+1
	jne	L3
	cmpa	1+foo
L3:
	rts

Test3:
	cmpb	#>foo
	jcs	L4
	subb	#>foo+0
	stab	bar
L4:
	clrb
	rts

Test4:
	ldx	#foo+8/2
	stx	ptr
	ldx	#foo+8/2
	stx	ptr2
	rts

Test5:
	ldaa	#<foo
	staa	lo
	ldaa	#>foo
	staa	hi
	rts
