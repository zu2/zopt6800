	tsx
	inc 1,x
	bne L1
	inc 0,x
L1:	tsx
	ldab 0,x
	beq L2
	ldx _p
L2:	tsx
	bne L3
	psha
L3:	tsx
	txs
	tsx
	jsr _f
	tsx
	tsx ; keep this comment
	rts
