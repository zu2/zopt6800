	.export Test2
	tsx
	tsx
	jmp 0,x

Test2:
	ldx #Target
	jmp 0,x
Target:	tsx
	rts
Table:	.word Case1,Case2
Case1:	inca
Case2:	rts
