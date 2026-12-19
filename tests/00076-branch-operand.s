	cmpa #<buf
	jne L1
	ldaa #<buf
	staa result
L1:	rts

	cmpb #>buf
	jeq L2
	rts
L2:	ldab #>buf
	stab result
	rts

	cpx #buf
	bne L3
	ldx #buf
	ldab 0,x
L3:	rts

	cpx ptr
	bne L4
	stab ptr+1
	ldx ptr
	ldab 0,x
L4:	rts

	cpx ptr
	bne L5
	stab ptr+2
	ldx ptr
	ldab 0,x
L5:	rts

	cpx #256
	bne L6
	ldx #0
	stx result
L6:	rts

	dex
	bne L7
	ldx #0
	stx result
L7:	rts
