	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	ldaa #10
	ldab value
	ldaa #11
	beq L1
	staa result
L1:
	rts

Test2:
	ldab #2
	tab
	ldab #3
	tba
	ldaa #4
	rts

Test3:
	clra
	ldaa value
	adcb #0
	rts

Test4:
	ldaa #1
	inx
	bne L2
	ldaa #2
	rts
L2:	staa result
	rts

Test5:
	ldab #1
	inx
	bne L3
	ldab #2
	rts
L3:	ldab #3
	rts

Test6:
	ldaa #5
	jsr func
	ldaa #6
	rts
