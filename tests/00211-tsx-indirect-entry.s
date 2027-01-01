L1:
	tsx
	inc 0,x
	bne L1
	rts

	.export Jump
Jump:
	jmp 0,x
