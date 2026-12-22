	stab _a
	stx _a-1
	ldab _a
	clra

	.code
	stab _a+1
	stx _a+$ffff
	ldab _a+1
	clra

	.code
	ldx #_a-1
	stab _a
	staa 1,x
	ldab _a
	clra

	.code
	ldx #_a+2
	staa 3,x
	adcb #2
	ldab _a+5
	stab _a+6
	clrb
	rts

	.code
	stab 0,x
	stx 255,x
	ldab 0,x
	clra

	.code
	staa 2+3,x
	adcb #2
	ldab 5,x
	stab 1,x
	clrb
	rts

	.code
	ldx #$ffff
	stab 1,x
	stx 0,x
	ldab 1,x
	clra

	.code
	stab $1234
	ldab $1234
	clra

	.code
	staa 0,x
	adcb #2
	ldab 0,x
	stab $1234
	clrb
	rts
