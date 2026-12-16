	jmp L2
L1:	incb
L2:	cmpb #10
	bcs L1
	beq L3
	decb
	jmp L2
L3:	rts
L4:	bne L4
	bra L2
other:	bra L3
