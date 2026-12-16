	ldaa #10
	psha
	ldab value
	ldaa #10
	beq L1
	clrb
L1:
	clra

	.code
	stab buf
	sev
	ldab buf
	bvs L2
	psha
L2:
	clrb

	.code
	stab buf
	inx
	ldab buf
	bcs L3
	clra
L3:
	beq L4
	clrb
L4:
	clra

	.code
	stab buf
	inx
	ldab buf
	adca #0

	.code
	ldab buf
	bitb #1
	ldaa other
	ldab buf
	bmi L5
	clra
L5:
	clrb
