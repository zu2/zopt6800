	beq	L1
	ldx	#$1234
	bra	L2
L1:
	ldx	#$1256
L2:
	tsx
	stx	0,x
	ins
	stx	255,x
	ldx	0,x
	nop
	cpx	3,x
	bne	L3
	staa	3,x
	nop
L3:
	rts
