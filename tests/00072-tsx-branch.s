	ldx _p
	stx saved
L1:
	tsx
	ldx 2,x
	ldab 0,x
	jeq L2
	tsx
	inc 1,x
	jmp L1
L2:
	tsx
	beq L3
	bmi L3
	psha
L3:
	tsx
	beq L4
	ldx _q
	bne L4
	psha
L4:
	tsx
	rts
