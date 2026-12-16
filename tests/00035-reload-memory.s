	stab buf+1
	stx buf
	ldab buf+1
	clra

	.code
	stab buf+2
	stx buf
	ldab buf+2
	clra

	.code
	stx buf
	clr buf+1
	ldx buf
	clra

	.code
	stab 1,x
	sts 0,x
	ldab 1,x
	clra

	.code
	stab buf
	staa 0,x
	ldab buf
	clra

	.code
	stab buf
	inc other
	ldab buf
	clra

	.code
	stab buf
	psha
	ldab buf
	pshb
	clra

	.code
	ldab buf
	bitb #1
	dec buf
	ldab buf
	clra

	.code
	stab	1,x
	pula
	ldab	1,x
	pulb
	ldab	1,x
