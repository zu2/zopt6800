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
	ldab #5
	cba
	jne L4
	ldaa #5
	staa result
L4:	rts

; CPX: C unchanged.
	sec
	cpx ptr
	jne L5
	ins
	jmi fail
	jvs fail
	jcc fail
	stx result
L5:	rts

	cpx #symbol
	jne L6
	ins
	jmi fail
	jvs fail
	jcs unknown
	stx result
L6:	rts

; BIT: A and C unchanged.
	sec
	bita #3
	jne L7
	ins
	jmi fail
	jcc fail
	tsta
	jeq unknown
L7:	rts

	tst value
	bne L8
	ins
	jmi fail
	stab result
L8:	rts

; N/Z refer to A.
	tsta
	bne L9
	ins
	jmi fail
	staa result
L9:	rts

; Z=1 after ADD does not imply C=V=0.
	adda #128
	bne L10
	ins
	jcs unknown
	jvs unknown
	staa result
L10:	rts

; TAP: N and Z are independent.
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
