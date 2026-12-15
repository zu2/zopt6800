	ldab 0,x
	bitb #1
	inx
	ldab 0,x
	pshb
	clra

	ldx 0,x
	ldx 0,x
	clra

	stx 0,x
	ldx 0,x

	ldaa value
	bita #1
	tba
	bita #1
	ldaa value
	psha
	clrb

	ldab 10,x
	stab 0,x
	ldab 10,x
	eorb #<165
