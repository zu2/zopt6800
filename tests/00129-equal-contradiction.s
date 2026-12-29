	.export Test2
	.export Test3
	.export Test4
; N=1, Z=1: taken path unreachable.
	tsta
	bpl L3
	ins
	beq L1
	ldab #7
	bra L2
L1:	ldab #8
L2:	stab result
L3:	rts

; N=1, Z=1: fallthrough unreachable.
Test2:
	tsta
	bpl L6
	ins
	bne L4
	ldab #8
	bra L5
L4:	ldab #7
L5:	stab result
L6:	rts

; TAP does not relate N to Z.
Test3:
	tap
	bpl L9
	ins
	beq L7
	ldab #7
	bra L8
L7:	ldab #8
L8:	stab result
L9:	rts

; Back edge can make Z=1 possible.
Test4:
	tsta
	bpl L12
L10:	beq L11
	ldaa value
	bra L10
L11:	staa result
L12:	rts
