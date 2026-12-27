; AND/BIT: N=0, Z unknown.
	anda #127
	jmi fail
	jeq unknown
	rts

	sec
	bitb #127
	jmi fail
	jcc fail
	jeq unknown
	rts

; Known accumulator, unknown operand.
	ldaa #127
	bita value
	jmi fail
	jeq unknown
	rts

; OR: N=1, Z=0.
	oraa #128
	jpl fail
	jeq fail
	rts

; OR: Z=0, N unknown.
	orab #1
	jeq fail
	jmi unknown
	rts

; ADD/SUB #0: V=C=0.
	adda #0
	jvs fail
	jcs fail
	jeq unknown
	rts

	subb #0
	jvs fail
	jcs fail
	jmi unknown
	rts

; ADC/SBC #255 with C=1: V=0, C=1.
	sec
	adca #255
	jvs fail
	jcc fail
	jeq unknown
	rts

	sec
	sbcb #255
	jvs fail
	jcc fail
	jmi unknown
	rts

; ROR/ROL with C=1.
	sec
	rora
	jpl fail
	jeq fail
	jcs unknown
	rts

	sec
	rolb
	jeq fail
	jmi unknown
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
