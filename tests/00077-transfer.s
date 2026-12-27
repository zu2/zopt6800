	staa 0,x
	adcb #2
	ldab 0,x
	stab 1,x
	clrb
	rts

	.code
	ldab 3,x
	incb
	ldaa 3,x
	staa 9,x
	clra
	rts

	.code
	stab 0,x
	incb
	stab 3,x
	ldab 0,x
	stab 1,x
	rts

	.code
	stab 0,x
	incb
	stab 3,x
	cpx 1,x
	ldab 0,x
	stab 2,x
	clrb
	rts
