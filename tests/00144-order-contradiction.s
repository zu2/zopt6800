	.export Test2
	.export Test3
	.export Test4
	.export Test5
; BHI after CMPA #255 is impossible.
	cmpa #255
	bhi L1
	ldab #7
	bra L2
L1:	ldab #8
L2:	stab result
	rts

; BLS after CMPA #255 is always true.
Test2:
	cmpa #255
	bls L3
	ldab #8
	bra L4
L3:	ldab #7
L4:	stab result
	rts

; Signed BGE is impossible for negative A and positive B.
Test3:
	oraa #128
	andb #127
	cba
	bge L5
	ldab #7
	bra L6
L5:	ldab #8
L6:	stab result
	rts

; BGT can be true when CPX high bytes are equal, low bytes differ.
Test4:
	ldx #15
	cpx #16
	bgt L7
	ldab #8
	bra L8
L7:	ldab #7
L8:	stab result
	rts

; Back edge widens A, making BHI possible on the next iteration.
Test5:
	ldab #7
	anda #127
L9:	cmpa #127
	bhi L10
	oraa #128
	bra L9
L10:	stab result
	rts
