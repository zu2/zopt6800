	cmpb #10
	jne L1
	ldab #10
	stab result
L1:	rts

	cmpa buf
	beq L2
	rts
L2:	ldaa buf
	staa result
	rts

	suba #7
	bne L3
	ldaa #0
	staa result
L3:	rts

	bcs L4
	cmpb #10
	jne L5
L4:	ldab #10
	stab result
L5:	rts

	cmpa buf
	bne L6
	stab buf
	ldaa buf
	staa result
L6:	rts

	cmpb 1,x
	bne L7
	inx
	ldab 1,x
	stab result
L7:	rts

	cmpb #10
	jne L8
	ldab #10
	jeq L8
	stab result
L8:	rts
