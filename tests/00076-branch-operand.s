	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	cmpa #<buf
	jne L1
	ldaa #<buf
	staa result
L1:	rts

Test2:
	cmpb #>buf
	jeq L2
	rts
L2:	ldab #>buf
	stab result
	rts

Test3:
	cpx #buf
	bne L3
	ldx #buf
	ldab 0,x
L3:	rts

Test4:
	cpx ptr
	bne L4
	stab ptr+1
	ldx ptr
	ldab 0,x
L4:	rts

Test5:
	cpx ptr
	bne L5
	stab ptr+2
	ldx ptr
	ldab 0,x
L5:	rts

Test6:
	cpx #256
	bne L6
	ldx #0
	stx result
L6:	rts

Test7:
	dex
	bne L7
	ldx #0
	stx result
L7:	rts
