L1:
	tsx
	inc 0,x
	bne L1
	rts

	.export L2
L2:
	tsx
	inc 0,x
	bne L2
	rts

	.export Call
Call:
	jsr L1
	rts

L3:
	tsx
	inc 0,x
	bne L3
	rts
	.word L3
