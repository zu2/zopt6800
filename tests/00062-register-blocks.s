	ldab #3
	beq L1
	jsr _f
L1:	nop
	ldaa #5
	bne L2
	inca
	rts
L2:	tab
	jmp L3
	clrb
	rts
L3:	nop
