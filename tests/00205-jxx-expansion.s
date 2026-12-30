	.export Start
	.export Pad
	.export Near
	.export Hop
	.export Pad2
	.export Pad3
	.export Far
Start:
	bne Near
	jcs Hop
Pad:
	inc 1000
	inc 1000
	inc 1000
	nop
Hop:
	jmp Far
Pad2:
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
Near:
	rts
Pad3:
	.ds 130
Far:
	rts
