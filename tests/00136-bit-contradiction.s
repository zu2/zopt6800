	.export Test2
	.export Test3
	.export Test4
; Z=0 and A=$00 contradict each other.
	anda #128
	beq L3
	ins
	bpl L1
	ldab #7
	bra L2
L1:	ldab #8
L2:	stab result
L3:	rts

; Same contradiction on fallthrough.
Test2:
	anda #128
	beq L6
	ins
	bmi L4
	ldab #8
	bra L5
L4:	ldab #7
L5:	stab result
L6:	rts

; With two possibly set bits, N=0 is possible.
Test3:
	anda #129
	beq L9
	ins
	bpl L7
	ldab #7
	bra L8
L7:	ldab #8
L8:	stab result
L9:	rts

; Back edge makes a previously contradictory path possible.
Test4:
	ldab #7
	anda #128
	beq L12
L10:	bpl L11
	oraa #1
	anda #1
	tsta
	bra L10
L11:	stab result
L12:	rts
