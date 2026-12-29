	.export Test2
	ldab buf
	bitb #1
L1:
	ldab buf
	nop
	bne L1
	rts

Test2:
	ldab buf
L2:
	ldab buf
	incb
	stab buf
	bne L2
	rts
