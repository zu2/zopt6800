	.export Test2
	.export Test3
	.export Test4
; Different instructions test the same memory byte.
	tstb
	bmi L1
	tst value
	bra L2
L1:	ldaa value
L2:	bne L3
	ldab value
	jne fail
L3:	rts

; Only one path tests value.
Test2:
	tstb
	bmi L4
	tst value
	bra L5
L4:	tst other
L5:	bne L6
	ldaa value
	jne unknown
L6:	rts

; Split register and memory equality on one path.
Test3:
	ldaa value
	tstb
	bmi L7
	tsta
	bra L8
L7:	tst value
	pula
L8:	bne L9
	ldab value
	jne fail
L9:	rts

; The back edge no longer tests value.
Test4:
	tst value
L10:	bne L11
	ldaa value
	jne unknown
L11:	tst other
	bra L10

fail:	staa error
	rts
unknown:	stab result
	rts
