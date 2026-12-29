	.export Test2
	ldab buf
	stab buf+1
	tba
	tsx
L1:	clr buf+1
	inca
	ins
	bne L1
	rts
Test2:
	ldab #3
	ldaa #7
	jmp L4
L2:	nop
	rts
L3:	bne L2
	inca
L4:	bne L3
	rts
