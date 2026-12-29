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
; CMPA, equality on taken path.
	cmpa #7
	jeq L1
	rts
L1:	ins
	jmi fail
	jvs fail
	jcs fail
	ldaa #7
	staa result
	rts

; CMPB, equality on fallthrough.
Test2:
	cmpb value
	jne L2
	ins
	jmi fail
	jvs fail
	jcs fail
	ldab value
	stab result
L2:	rts

; CBA: A == B, then A - B == 0.
Test3:
	cba
	jne L3
	ins
	jmi fail
	jvs fail
	jcs fail
	sba
	jne fail
	staa result
L3:	rts

; CBA with known B.
Test4:
	ldab #5
	cba
	jne L4
	ldaa #5
	staa result
L4:	rts

; CPX: C unchanged.
Test5:
	sec
	cpx ptr
	jne L5
	ins
	jmi fail
	jvs fail
	jcc fail
	stx result
L5:	rts

Test6:
	cpx #symbol
	jne L6
	ins
	jmi fail
	jvs fail
	jcs unknown
	stx result
L6:	rts

; BIT: A and C unchanged.
Test7:
	sec
	bita #3
	jne L7
	ins
	jmi fail
	jcc fail
	tsta
	jeq unknown
L7:	rts

Test8:
	tst value
	bne L8
	ins
	jmi fail
	stab result
L8:	rts

; N/Z refer to A.
Test9:
	tsta
	bne L9
	ins
	jmi fail
	staa result
L9:	rts

; Z=1 after ADD does not imply C=V=0.
Test10:
	adda #128
	bne L10
	ins
	jcs unknown
	jvs unknown
	staa result
L10:	rts

; TAP: N and Z are independent.
Test11:
	tap
	bne L11
	ins
	jmi unknown
	staa result
L11:	rts

fail:
	staa error
	rts

unknown:
	stab result
	rts
