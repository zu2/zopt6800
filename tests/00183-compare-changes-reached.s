	.export Test2
	.export Test3
; Preserve N/V across STAA and exclude a contradictory path.
	cmpa #64
	bne L1
	staa saved
L1:	blt L2
	bita #64
	beq L3
	ldab #7
	bra L4
L3:	ldab #8
L4:	stab result
L2:	rts

; CLRB changes Z on the non-equal path.
Test2:
	cmpa #64
	beq L5
	clrb
L5:	bne L6
	staa result
L6:	rts

; CPX: N/V refer to XH, not XL.
Test3:
	cpx #$4000
	bne L7
	stx saved
L7:	blt L8
	stx ptr
	ldaa ptr
	bita #64
	beq L9
	ldab #7
	bra L10
L9:	ldab #8
L10:	stab result
L8:	rts
