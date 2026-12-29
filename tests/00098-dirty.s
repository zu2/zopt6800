	.export Test2
	.export Test3
	ldab buf
	cmpb #3
	ldab buf
	bcs L1
	stab buf
L1:
	tstb
	jpl L2
	clrb
L2:
	clra
	rts

Test2:
	ldab buf
L3:
	tstb
	jpl L4
	cmpb #3
	ldab buf
	bra L3
L4:
	clra
	rts

Test3:
	tsx
	stab 0,x
	cmpb #3
	tsx
	ldab 0,x
	tstb
	jpl L5
	clrb
L5:
	clra
	rts
