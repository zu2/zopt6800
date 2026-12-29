	.export Test2
	.export Test3
	.export Test4
	.export Test5
	ldab buf
	cmpb #3
	ldab buf
	ldab buf
	beq L1
	incb
L1:	rts

Test2:
	ldab buf
	cmpb #3
	ldab buf
	ldab buf
	bvs L2
	incb
L2:	clra
	rts

Test3:
	stab buf
	inx
	ldab buf
	bmi L3
	incb
L3:	clra
	rts

Test4:
	stab buf
	inx
	ldab buf
	beq L4
	incb
L4:	clra
	rts

Test5:
	ldx #buf+1
L5:	ldx #buf+1
	cpx end
	bne L5
	rts
