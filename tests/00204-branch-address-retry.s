	.export Start
	.export Pad
	.export End
	.export buf
Start:
	bne End
	ldx #buf
	stab 0,x
	jmp End
Pad:
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	inc 1000
	nop
	nop
End:
	rts
buf:
	.byte 0
