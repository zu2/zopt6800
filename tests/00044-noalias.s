	stab __L_6+1
	staa __L_6
	ldx #_w
	stx __L_5
	ldab __L_6+1
	ldaa __L_6
	aslb

	.code
	stab _a
	staa _ab
	ldab _a
	clra

	.code
	stab _a+1
	stx _a
	ldab _a+1
	clra

	.code
	stab _a
	staa other
	ldab _a
	clra

	.code
	stab @long
	staa _a
	ldab @long
	clra

	.code
	stab _a
	staa @_a
	ldab _a
	clra

	.code
	stab _a
	staa 0,x
	ldab _a
	clra

	.code
	stab _a
	staa _b
	ldab _a
	beq L1
	clra
L1:
	rts

	.code
	ldx #_a+1
	stab _a+3
	staa 1,x
	ldab _a+3
	clra

	.code
	ldx #_a+1
	stab _a+3
	staa 2,x
	ldab _a+3
	clra

	.code
	tsx
	stab 0,x
	staa @long
	ldab 0,x
	clra
