	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
	.export Test11
; AND/BIT: N=0, Z unknown.
	anda #127
	jmi fail
	jeq unknown
	rts

Test2:
	sec
	bitb #127
	jmi fail
	jcc fail
	jeq unknown
	rts

; Known accumulator, unknown operand.
Test3:
	ldaa #127
	bita value
	jmi fail
	jeq unknown
	rts

; OR: N=1, Z=0.
Test4:
	oraa #128
	jpl fail
	jeq fail
	rts

; OR: Z=0, N unknown.
Test5:
	orab #1
	jeq fail
	jmi unknown
	rts

; ADD/SUB #0: V=C=0.
Test6:
	adda #0
	jvs fail
	jcs fail
	jeq unknown
	rts

Test7:
	subb #0
	jvs fail
	jcs fail
	jmi unknown
	rts

; ADC/SBC #255 with C=1: V=0, C=1.
Test8:
	sec
	adca #255
	jvs fail
	jcc fail
	jeq unknown
	rts

Test9:
	sec
	sbcb #255
	jvs fail
	jcc fail
	jmi unknown
	rts

; ROR/ROL with C=1.
Test10:
	sec
	rora
	jpl fail
	jeq fail
	jcs unknown
	rts

Test11:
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
