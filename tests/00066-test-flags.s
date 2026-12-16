	ldab buf
	tsx
	tstb
	beq L1
	incb
L1:	clra
	rts

	anda #1
	clc
	tsta
	adcb #0
	rts

	ldab buf
	sec
	tstb
	adca #0
	rts

	inx
	cpx #0
	beq L2
	incb
L2:	clra
	rts

	inx
	cpx #0
	bmi L3
	incb
L3:	clra
	rts

	beq L4
	ldab a1
	bra L5
L4:	ldab a2
L5:	tstb
	beq L6
	incb
L6:	clra
	rts

	beq L7
	ldab a1
	bra L8
L7:	cmpb #3
L8:	tstb
	beq L9
	incb
L9:	clra
	rts

	cmpb #3
	tstb
	tstb
	beq L10
	incb
L10:	clra
	rts
