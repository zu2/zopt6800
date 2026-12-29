	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; A+C+16=16..32, H and bit 4 unknown.
	anda #15
	adca #16
	jmi fail
	jeq fail
	jvs fail
	jcs fail
	ldab other
	bita #192
	jne fail
	bita #16
	jeq unknown
	rts

; 128..143 + 127 + C = 255..271.
Test2:
	anda #15
	oraa #128
	adca #127
	jvs fail
	jcs unknown
	jeq unknown
	jmi unknown
	rts

; 32..47 - 16 - C = 15..31.
Test3:
	andb #15
	orab #32
	sbcb #16
	jcs fail
	jvs fail
	jmi fail
	jeq fail
	ldaa other
	bitb #224
	jne fail
	bitb #16
	jeq unknown
	rts

; Borrow can only occur for B=0 and C=1.
Test4:
	andb #15
	sbcb #0
	jvs fail
	jcs unknown
	jeq unknown
	rts

; Known carry in: 0..15 + 15 + 1 = 16..31.
Test5:
	anda #15
	sec
	adca #15
	jmi fail
	jeq fail
	jvs fail
	jcs fail
	ldab other
	bita #16
	jeq fail
	rts

; Known borrow in: 0..15 - 15 - 1 = 240..255.
Test6:
	andb #15
	sec
	sbcb #15
	jcc fail
	jpl fail
	jvs fail
	jeq fail
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
