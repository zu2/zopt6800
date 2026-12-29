	.export TestIO
	tsx
	ldab 3,x
	pshb
	ldab 7,x
	pula
	cba
	rts

	.code
	ldaa _a
	psha
	ldaa #5
	pulb
	rts

	.code
	pshb
	ldab @tmp
	pula
	rts

	.code
	psha
	ldaa _a
	pulb
	rts

	.code
	tsx
	ldab 1,x
	pshb
	ldab 2,x
	pula
	tsta
	bne L1
	inx
L1:
	clc
	rts

	.code
	ldaa _a
	psha
	ldaa #5
	pulb
	tstb
	adca #1
	rts

	.code
	pshb
	ldab 0,x
	pula
	rts

	.code
TestIO:
	ldab $8000
	pshb
	ldab $8001
	pula
	tsta
	rts
