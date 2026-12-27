	ldaa #128
	staa buf
	lsrb
	pshb
	ldaa #128
	bmi L1
	inca
L1:
	clrb
	stab buf
	clr tmp
	clrb
	beq L2
	incb
L2:
	clra
	staa buf
	comb
	clra
	bcs L3
	incb
L3:
	clrb
	stab buf
	ldaa val
	bne L4
	clr tmp
L4:
	clrb
	beq L5
	inca
L5:
	rts
