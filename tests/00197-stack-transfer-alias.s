	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
; PSHB writes the byte loaded by LDAB.
	lds #buf
	ldab #7
	pshb
	ldab buf
	pula
	rts

; PSHA writes the byte loaded by LDAA.
Test2:
	lds #$8000
	ldaa #7
	psha
	ldaa $8000
	pulb
	rts

; An ordinary indexed stack address can be used after INX.
Test3:
	tsx
	inx
	pshb
	ldab 0,x
	pula
	rts

; X = SP and the load reads the pushed byte.
Test4:
	tsx
	dex
	psha
	ldaa 0,x
	pulb
	rts

; X = SP but the load reads a different byte.
Test5:
	tsx
	dex
	psha
	ldaa 1,x
	pulb
	rts

; The indexed operand resolves to an absolute address.
Test6:
	ldx #$8000
	pshb
	ldab 0,x
	pula
	rts

; A push to a named location is observable after the pull.
Test7:
	lds #buf
	pshb
	ldab #5
	pula
	ldab buf
	rts

; An absolute stack address remains observable with an immediate load.
Test8:
	lds #$8000
	psha
	ldaa #5
	pulb
	rts

; A symbolic indexed address may be disjoint from the stack.
Test9:
	ldx #buf
	pshb
	ldab 0,x
	pula
	rts
