	.export Test2
	.export Test3
	.export Test4
	ldx ptr
	beq L1
	ldab 0,x
	bne L1
	rts
L1:
	ldx ptr
	ldab 1,x
	rts

Test2:
	ldab buf
	beq L2
	clra
L2:
	ldab buf
	addb #3
	rts

Test3:
	ldab buf
	beq L3
	incb
	bmi L3
	rts
L3:
	ldab buf
	clra
	rts

Test4:
	ldab buf
	beq L4
	cmpb #5
L4:
	ldab buf
	bne L5
	clra
L5:
	rts
