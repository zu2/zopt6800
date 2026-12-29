	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	ldab buf
	tsx
	tstb
	beq L1
	incb
L1:	clra
	rts

Test2:
	anda #1
	clc
	tsta
	adcb #0
	rts

Test3:
	ldab buf
	sec
	tstb
	adca #0
	rts

Test4:
	inx
	cpx #0
	beq L2
	incb
L2:	clra
	rts

Test5:
	inx
	cpx #0
	bmi L3
	incb
L3:	clra
	rts

Test6:
	beq L4
	ldab a1
	bra L5
L4:	ldab a2
L5:	tstb
	beq L6
	incb
L6:	clra
	rts

Test7:
	beq L7
	ldab a1
	bra L8
L7:	cmpb #3
L8:	tstb
	beq L9
	incb
L9:	clra
	rts

Test8:
	cmpb #3
	tstb
	tstb
	beq L10
	incb
L10:	clra
	rts
