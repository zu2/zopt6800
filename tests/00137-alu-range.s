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
; A=0..15, A+16=16..31.
	anda #15
	adda #16
	jmi fail
	jeq fail
	jvs fail
	jcs fail
	ldab other
	bita #16
	jeq fail
	bita #224
	jne fail
	rts

; A+1=1..16: nonzero without a known set bit.
Test2:
	anda #15
	adda #1
	jeq fail
	jmi fail
	jvs fail
	jcs fail
	rts

; Even A + 1 is odd.
Test3:
	anda #254
	adda #1
	jcs fail
	jvs fail
	ldab other
	bita #1
	jeq fail
	rts

; A=240..255, A+16=0..15.
Test4:
	oraa #240
	adda #16
	jcc fail
	jmi fail
	jvs fail
	jeq unknown
	rts

; CMP does not change A.
Test5:
	anda #15
	cmpa #16
	jcc fail
	jpl fail
	jvs fail
	jeq fail
	bita #240
	jne fail
	rts

; 0..15 - 16 = 240..255.
Test6:
	andb #15
	subb #16
	jcc fail
	jpl fail
	jvs fail
	jeq fail
	ldaa other
	bitb #240
	jeq fail
	rts

; 64..127 + 64 overflows.
Test7:
	anda #63
	oraa #64
	adda #64
	jvc fail
	jpl fail
	jcs fail
	jeq fail
	rts

; 128..143 - 16 overflows.
Test8:
	anda #15
	oraa #128
	suba #16
	jvc fail
	jmi fail
	jcs fail
	jeq fail
	rts

; INC preserves C=1.
Test9:
	sec
	anda #63
	inca
	jcc fail
	jmi fail
	jvs fail
	jeq fail
	rts

; DEC preserves C=0, result 63..126.
Test10:
	clc
	anda #63
	oraa #64
	deca
	jcs fail
	jmi fail
	jvs fail
	jeq fail
	rts

; NEG of 1..15.
Test11:
	andb #15
	orab #1
	negb
	jcc fail
	jpl fail
	jvs fail
	jeq fail
	ldaa other
	bitb #1
	jeq fail
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
