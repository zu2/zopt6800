	tsx
	tsx
	jmp 0,x

	ldx #Target
	jmp 0,x
Target:	tsx
	rts
Table:	.word Case1,Case2
Case1:	inca
Case2:	rts
