	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	cmpb #10
	jne L1
	ldab #10
	stab result
L1:	rts

Test2:
	cmpa buf
	beq L2
	rts
L2:	ldaa buf
	staa result
	rts

Test3:
	suba #7
	bne L3
	ldaa #0
	staa result
L3:	rts

Test4:
	bcs L4
	cmpb #10
	jne L5
L4:	ldab #10
	stab result
L5:	rts

Test5:
	cmpa buf
	bne L6
	stab buf
	ldaa buf
	staa result
L6:	rts

Test6:
	cmpb 1,x
	bne L7
	inx
	ldab 1,x
	stab result
L7:	rts

Test7:
	cmpb #10
	jne L8
	ldab #10
	jeq L8
	stab result
L8:	rts
