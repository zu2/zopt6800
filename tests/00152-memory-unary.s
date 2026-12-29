	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
; NEG $80 -> $80, N=V=C=1.
	ldaa #128
	staa value
	neg value
	jpl fail
	jvc fail
	jcc fail
	jeq fail
	rts

; COM $FF -> 0, C=1.
Test2:
	ldaa #255
	staa value
	com value
	jne fail
	jmi fail
	jvs fail
	jcc fail
	rts

; ASL $80 -> 0, V=C=1.
Test3:
	ldaa #128
	staa value
	asl value
	jne fail
	jmi fail
	jvc fail
	jcc fail
	rts

; LSR 1 -> 0, V=C=1.
Test4:
	ldaa #1
	staa value
	lsr value
	jne fail
	jmi fail
	jvc fail
	jcc fail
	rts

; ASR $80 -> $C0, N=V=1, C=0.
Test5:
	ldaa #128
	staa value
	asr value
	jeq fail
	jpl fail
	jvc fail
	jcs fail
	rts

; ROL $80 with C=1 -> 1.
Test6:
	ldaa #128
	staa value
	sec
	rol value
	jeq fail
	jmi fail
	jvc fail
	jcc fail
	rts

; ROL $80 with unknown C -> 0 or 1.
Test7:
	ldaa #128
	staa value
	rol value
	jmi fail
	jvc fail
	jcc fail
	jeq unknown
	rts

; ROR 1 with C=0 -> 0.
Test8:
	ldaa #1
	staa value
	clc
	ror value
	jne fail
	jmi fail
	jvc fail
	jcc fail
	rts

; ROR 1 with unknown C -> 0 or $80.
Test9:
	ldaa #1
	staa value
	ror value
	jcc fail
	jeq unknown
	rts

; CLR sets Z even if the old byte is unknown.
Test10:
	clr value
	jne fail
	jmi fail
	jvs fail
	jcs fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
