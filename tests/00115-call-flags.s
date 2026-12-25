	tstb
	jsr save
	tstb
	beq L1
	incb
L1:
	rts
	.export f
f:
	tstb
	jsr test
	tstb
	jsr byte
	tstb
	jsr flag
	tstb
	jsr test
	clc
	jsr carry
	tstb
	jsr carry
	rts
	.export g
g:
	tstb
	jsr test
	bne L2
	jsr byte
L2:
	tstb
	jsr save
	tstb
	bne L2
	rts
