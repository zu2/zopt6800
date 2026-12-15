	.export L1
	sec
	ldab #1
	tstb
	jsr __lt8u
	ldab buf
	tstb
	jsr __eq8
	ldaa buf
	tsta
	jsr func
	ldab buf
	tstb
	jsr 0,x
	ldab buf
	tstb
	jsr func+1
	stab buf
	inx
	ldab buf
	jsr __eq8
	stab buf
	inx
	ldab buf
	jsr func
	ldab buf
	tstb
	rts
L1:
	ldaa buf
	tsta
	rti
