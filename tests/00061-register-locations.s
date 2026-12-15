	ldab buf
	beq L1
	stab buf+1
L1:	nop
	beq L2
	stab buf+1
	jmp L3
L2:	nop
L3:	nop
	stab buf+2
	stab buf+1
	clr buf+1
	nop
	ldx ptr
	stx ptr+2
	clr ptr+1
	nop
