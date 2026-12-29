	.export Test2
	.export Test3
	tsx
	stx	ptr
	ldab	2,x
	cmpb	#3
	ldx	ptr
	beq	L2
	ldab	2,x
	tsx
L2:	stab	result
	rts

Test2:
	ldx	#foo
	stx	ptr
	cmpb	#3
	ldx	ptr
	beq	L3
	ldx	#foo
L3:	stx	result
	rts

Test3:
	ldaa	#10
	cmpa	#20
	ldaa	#10
	beq	L1
	staa	result
L1:
	rts
