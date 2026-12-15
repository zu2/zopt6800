	ldab 0,x
	jeq L1
	ldab 0,x
	inx
	stab buf
L1:
	ldab 5,x
	cmpb #48
	bcs L2
	ldab 5,x
	subb #<48
	stab 5,x
L2:
	ldaa value
	cmpa #10
	bcs L3
	ldaa value
	beq L3
	inca
L3:
	ldab 0,x
	bne L4
	inx
	ldab 0,x
L4:
	pshb
	bcs L5
	ldab buf
	beq L6
L5:
	ldab buf
	stab value
L6:
	rts
