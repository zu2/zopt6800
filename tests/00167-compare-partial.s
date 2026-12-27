; Equality survives a change to C, but does not restore C.
	cmpa #5
	sec
	bne L1
	ldaa #5
	jcc fail
	staa result
L1:	rts

; INX changes Z but not C.
	cmpa #127
	inx
	bcc L2
	bita #128
	jne fail
L2:	rts

; STAA changes memory, but preserves C and does not change A.
	cmpa #127
	staa value
	bcc L10
	jmi fail
	staa result
L10:	rts

; Z comes from INX, not CMPA.
	cmpa #5
	inx
	bne L3
	ldaa #5
	staa result
L3:	rts

; CLV breaks signed comparison using N/V.
	cmpa #1
	clv
	bmi L4
	tsta
	jmi unknown
L4:	rts

; BIT's N survives INX.
	bita #128
	inx
	bpl L5
	tsta
	jpl fail
L5:	rts

; BIT's Z does not survive INX.
	ldaa #128
	bita value
	inx
	beq L6
	ldab value
	jpl unknown
L6:	rts

; BIT's Z survives SEV, but the new V must not be cleared.
	ldaa #128
	bita value
	sev
	bne L11
	jvc fail
	ldab value
	jmi fail
	stab result
L11:	rts

; CPX: Z survives SEV, C is independent of CPX.
	sec
	cpx #$1234
	sev
	bne L7
	jvc fail
	jcc fail
	ldx #$1234
	stx result
L7:	rts

; CPX's N alone is not a signed comparison after CLV.
	cpx #$0100
	clv
	bmi L8
	cpx #0
	jmi unknown
L8:	rts

; BHI also tests Z, which now comes from INX.
	cmpa #127
	inx
	bhi L9
	bita #128
	jne unknown
L9:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
