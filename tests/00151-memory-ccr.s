	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; TST reads a known zero without changing memory.
	clra
	staa value
	tst value
	jne fail
	jmi fail
	jvs fail
	jcs fail
	rts

; Partially known negative byte.
Test2:
	oraa #128
	staa value
	tst value
	jpl fail
	jeq fail
	rts

; INC: signed overflow, C unchanged.
Test3:
	ldaa #127
	staa value
	sec
	inc value
	jpl fail
	jvc fail
	jeq fail
	jcc fail
	rts

; DEC: signed overflow, C unchanged.
Test4:
	ldab #128
	stab value
	clc
	dec value
	jmi fail
	jvc fail
	jeq fail
	jcs fail
	rts

; INC: 0..15 -> 1..16.
Test5:
	anda #15
	staa value
	inc value
	jeq fail
	jmi fail
	jvs fail
	rts

; Indexed DEC: 1 -> 0.
Test6:
	tsx
	ldab #1
	stab 0,x
	dec 0,x
	jne fail
	jmi fail
	jvs fail
	rts

fail:	staa error
	rts
