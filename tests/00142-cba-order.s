	.export Test2
	.export Test3
	.export Test4
; A=32..63 or 96..127, B=0..63. A < B.
	anda #127
	oraa #32
	andb #63
	cba
	bcc L1
	bita #64
	jne fail
	bitb #32
	jeq fail
	rts
L1:	rts

; A=128..191, B=160..191 or 224..255. Signed A > B.
Test2:
	anda #63
	oraa #128
	orab #160
	cba
	ble L2
	bitb #64
	jne fail
	bita #32
	jeq fail
	rts
L2:	rts

; CMP memory: B == [value].
Test3:
	anda #127
	oraa #32
	andb #63
	stab value
	cmpa value
	bcc L3
	bita #64
	jne fail
	bitb #32
	jeq fail
	rts
L3:	rts

; Equal masks do not imply equal operands.
Test4:
	anda #63
	andb #63
	cba
	bcs unknown
	bne unknown
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
