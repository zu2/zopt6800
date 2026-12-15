	ldab buf
	beq L1
	clra
L1:	nop
	bne L2
	incb
L2:	nop
	tsx
	ldaa #7
	tab
	beq L3
	ins
	ldaa #8
	bne L3
	rts
L3:	nop
	ldx ptr
	jmp L4
	ldx other
	rts
L4:	nop
	ldab buf
L5:	nop
	incb
	bne L5
	rts
	.export L6
	clra
	bne L6
L6:	nop
	.word L7
	clrb
	beq L7
L7:	nop
