	.export Test2
	.export Test3
	.export Test4
; A=B, ABA is a left shift, result is even.
	anda #63
	tab
	aba
	jcs fail
	jmi fail
	jvs fail
	ldab other
	bita #1
	jne fail
	rts

; A=B=64..127: N=V=1, C=Z=0.
Test2:
	anda #63
	oraa #64
	tab
	aba
	jcs fail
	jpl fail
	jvc fail
	jeq fail
	ldab other
	bita #1
	jne fail
	rts

; The same known bits do not imply A=B.
Test3:
	anda #63
	andb #63
	aba
	jmi fail
	jcs fail
	jvs fail
	bita #1
	jeq unknown
	rts

; Same memory operand, unknown input carry.
Test4:
	anda #63
	staa value
	adca value
	jcs fail
	jmi fail
	jvs fail
	ldab other
	bita #1
	jne unknown
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
