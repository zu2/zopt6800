	ldab 0,x
	inx
	ldab 0,x
	clra

	ldx 0,x
	ldx 0,x
	clra

	stx 0,x
	ldx 0,x

	ldaa value
	tba
	ldaa value
	clrb

	ldab 10,x
	stab 0,x
	ldab 10,x
	eorb #<165
