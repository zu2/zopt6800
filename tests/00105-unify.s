	.export Test2
	.export Test3
	.export Test4
	ldx	#$ff00
	clra
	deca
	ldab	#255
	incb
	inca
	decb
	clrb
	stx	word
	rts
Test2:
	ldx	word
	ldab	word
	ldaa	word+1
	cmpa	#7
	bne	L1
	cmpb	word+1
	bne	L1
	nop
L1:
	rts
Test3:
	ldaa	#3
	staa	word
	ldab	#4
	stab	word+1
	cpx	word
	beq	L2
	rts
L2:
	rts
Test4:
	clrb
	tsta
	beq	L3
	rts
L3:
	rts
