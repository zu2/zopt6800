; Keep the relationship after the last register leaves the value.
	ldaa value
	tab
	tst value
	pula
	pulb
	bne L1
	ldaa value
	jne fail
L1:	rts

; INC/DEC track their result even when none of its bits are known.
	inc value
	bne L2
	ldaa value
	jne fail
L2:	rts

	dec value
	bpl L3
	ldab value
	jpl fail
L3:	rts

; INX writes Z but preserves N.
	tst value
	inx
	bpl L4
	ldab value
	jpl fail
L4:	rts

	tst value
	inx
	bne L5
	ldab value
	jne unknown
L5:	rts

; A store replaces the tested memory value.
	tst value
	bne L6
	stab value
	ldaa value
	jne unknown
L6:	rts

; TSX changes the meaning of indexed locations without writing CCR.
	tst 0,x
	tsx
	bne L7
	ldaa 0,x
	jne unknown
L7:	rts

; The released stack byte must not be recovered from CCR.
	tsx
	tst 0,x
	ins
	bne L8
	ldaa 0,x
	jne unknown
L8:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
