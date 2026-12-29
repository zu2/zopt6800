	.export Test2
	.export Test3
	.export Test4
; Never taken: B=7 at L2.
	ldaa #1
	tsta
	beq L1
	ldab #7
	bra L2
L1:	ldab #8
L2:	stab result
	rts

; Always taken: A=7 at L4.
Test2:
	ldab #0
	beq L3
	ldaa #8
	bra L4
L3:	ldaa #7
L4:	staa result
	rts

; Back edge makes L6 reachable.
Test3:
	ldaa #7
	ldab #0
L5:	tstb
	bne L6
	incb
	bra L5
L6:	staa result
	rts

; Back edge makes fallthrough reachable.
Test4:
	ldaa #9
	ldab #1
L7:	tstb
	bne L8
	staa result
	rts
L8:	decb
	bra L7
