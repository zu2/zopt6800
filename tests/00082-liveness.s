	.export Test2
	.export L2
	ldab value
	clc
	tstb
	adca #0
	rts

Test2:
	ldab buf
	sec
	tstb
L1:
	inx
	bne L1
	cmpa #5
	rts

L2:
	adca #0
	ldab buf
	sec
	tstb
	bne L2
	cmpa #5
	rts
