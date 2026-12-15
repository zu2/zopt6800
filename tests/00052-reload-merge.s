	ldx ptr
	beq L1
	ldab 0,x
	bne L1
	rts
L1:
	ldx ptr
	ldab 1,x
	rts

	ldab buf
	beq L2
	clra
L2:
	ldab buf
	addb #3
	rts

	ldab buf
	beq L3
	incb
	bmi L3
	rts
L3:
	ldab buf
	clra
	rts

	ldab buf
	beq L4
	cmpb #5
L4:
	ldab buf
	bne L5
	clra
L5:
	rts
