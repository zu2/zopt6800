	ldaa #10
	ldab value
	ldaa #11
	beq L1
	staa result
L1:
	rts

	ldab #2
	tab
	ldab #3
	tba
	ldaa #4
	rts

	clra
	ldaa value
	adcb #0
	rts

	ldaa #1
	inx
	bne L2
	ldaa #2
	rts
L2:	staa result
	rts

	ldab #1
	inx
	bne L3
	ldab #2
	rts
L3:	ldab #3
	rts

	ldaa #5
	jsr func
	ldaa #6
	rts
