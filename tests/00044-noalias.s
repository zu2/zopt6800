	stab __L_6+1
	staa __L_6
	ldx #_w
	stx __L_5
	ldab __L_6+1
	ldaa __L_6
	aslb

	stab _a
	staa _ab
	ldab _a
	clra

	stab _a+1
	stx _a
	ldab _a+1
	clra

	stab _a
	staa other
	ldab _a
	clra

	stab _a
	staa 0,x
	ldab _a
	clra

	stab _a
	staa _b
	ldab _a
	beq L1
	clra
L1:
	rts
