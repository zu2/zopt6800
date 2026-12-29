	.export Test2
	.export Test3
	.export Test4
	.export Test5
; Different registers on each path, same memory value.
	tsta
	bmi L1
	ldaa #5
	staa buf
	bra L2
L1:	ldab #5
	stab buf
L2:	ldx #0
	ldaa buf
	cmpa #5
	jne fail
	rts

; Keep the common known bits, not a constant.
Test2:
	tsta
	bmi L3
	ldaa #4
	staa buf
	bra L4
L3:	ldaa #6
	staa buf
L4:	pula
	ldab buf
	bitb #4
	jeq fail
	bitb #2
	jeq unknown
	rts

; Keep memory equality on both paths without register equality.
Test3:
	tsta
	bmi L5
	staa buf
	staa buf+1
	pula
	bra L6
L5:	stab buf
	stab buf+1
	pulb
L6:	ldaa buf
	cmpa buf+1
	jne fail
	staa result
	rts

; Memory equality is lost if either path writes a different byte.
Test4:
	staa buf
	staa buf+1
	tstb
	beq L7
	stab buf+1
L7:	pula
	ldaa buf
	cmpa buf+1
	jne unknown
	rts

; A location missing from one path must not survive merging.
Test5:
	tsta
	beq L8
	clr buf
L8:	tst buf
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
