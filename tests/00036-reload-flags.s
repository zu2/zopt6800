	ldaa #10
	psha
	ldab value
	ldaa #10
	beq L1
	clrb
L1:
	clra

	stab buf
	sev
	ldab buf
	bvs L2
	psha
L2:
	clrb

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

	stab buf
	inx
	ldab buf
	adca #0

	ldab buf
	bitb #1
	ldaa other
	ldab buf
	bmi L5
	clra
L5:
	clrb
