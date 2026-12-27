	tsx
L1:
	tsx
	inc 0,x
	bne L1
L2:
	tsx
	inc 0,x
	ldx _p
	bne L2
L3:
	tsx
	inc 1,x
	bne L3
L4:
	tsx
	inc 0,x
	beq L4
	pulb
	bne L4
	rts
