	stab buf+1
	stx buf
	ldab buf+1
	clra

	stab buf+2
	stx buf
	ldab buf+2
	clra

	stx buf
	clr buf+1
	ldx buf
	clra

	stab 1,x
	sts 0,x
	ldab 1,x
	clra

	stab buf
	staa 0,x
	ldab buf
	clra

	stab buf
	inc other
	ldab buf
	clra

	stab buf
	psha
	ldab buf
	pshb
	clra

	ldab buf
	bitb #1
	dec buf
	ldab buf
	clra

	stab	1,x
	pula
	ldab	1,x
	pulb
	ldab	1,x
