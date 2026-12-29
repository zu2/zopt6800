	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; XH=1, unknown XL: INX gives XH=1 or 2.
	ldaa #1
	staa ptr
	ldx ptr
	inx
	jeq fail
	stx result
	ldaa result
	bita #252
	jne fail
	rts

; XH=2, unknown XL: DEX gives XH=1 or 2.
Test2:
	ldaa #2
	staa ptr
	ldx ptr
	dex
	jeq fail
	stx result
	ldaa result
	bita #252
	jne fail
	rts

; Even XL + 1 is odd; no carry.
Test3:
	andb #254
	stab ptr+1
	ldx ptr
	inx
	jeq fail
	stx result
	ldab result+1
	bitb #1
	jeq fail
	rts

; Odd XL - 1 is even; no borrow.
Test4:
	orab #1
	stab ptr+1
	ldx ptr
	dex
	jeq unknown
	stx result
	ldab result+1
	bitb #1
	jne fail
	rts

; Carry: even XH + 1 is odd.
Test5:
	anda #254
	staa ptr
	ldab #255
	stab ptr+1
	ldx ptr
	inx
	stx result
	ldaa result
	bita #1
	jeq fail
	rts

; Borrow: odd XH - 1 is even.
Test6:
	oraa #1
	staa ptr
	clrb
	stab ptr+1
	ldx ptr
	dex
	jeq fail
	stx result
	ldaa result
	bita #1
	jne fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
