; AND/OR/EOR/COM and shifts.
	anda #15
	oraa #128
	eora #128
	coma
	lsra
	ldab other
	bita #64
	jeq fail
	bita #128
	jne fail
	bita #1
	jeq unknown
	rts

; ROL: known input C, then known output C.
	anda #127
	sec
	rola
	jcs fail
	ldab other
	bita #1
	jeq fail
	rts

; ROL with unknown input C.
	anda #1
	rola
	jcs fail
	ldab other
	bita #128
	jne fail
	bita #1
	jeq unknown
	rts

; ASR: sign bit propagates.
	orab #128
	asrb
	ldaa other
	bitb #64
	jeq fail
	bitb #128
	jeq fail
	rts

; BMI/BPL: N survives later CCR writes.
	tsta
	bmi L1
	ldab other
	tsta
	jmi fail
	rts
L1:	ldab other
	tsta
	jpl fail
	rts

; BIT: Z=1 clears every tested bit.
	bita #3
	bne L2
	ldab other
	bita #1
	jne fail
	bita #2
	jne fail
L2:	rts

; BIT: Z=0 sets a single tested bit.
	bitb #4
	beq L3
	ldaa other
	bitb #4
	jeq fail
L3:	rts

; BIT: multiple tested bits need not all be set.
	bita #3
	beq L4
	ldab other
	bita #1
	jeq unknown
L4:	rts

; BIT #128: Z=0 implies N=1.
	bita #128
	beq L6
	jpl fail
	ldab other
	tsta
	jpl fail
L6:	rts

; XH sign bit from CPX #0.
	cpx #0
	bmi L5
	ldaa other
	stx result
	jmi fail
	cpx #32768
	jeq fail
L5:	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
