	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
; Unsigned A < 64, fallthrough.
	cmpa #64
	bcc L1
	ldab other
	bita #192
	jne fail
	rts
L1:	rts

; Unsigned B >= 192, taken.
Test2:
	cmpb #192
	bcc L2
	rts
L2:	ldaa other
	bitb #128
	jeq fail
	bitb #64
	jeq fail
	rts

; Unsigned A <= 63.
Test3:
	cmpa #63
	bhi L3
	ldab other
	bita #192
	jne fail
	rts
L3:	rts

; Unsigned A > 191.
Test4:
	cmpa #191
	bls L4
	ldab other
	bita #128
	jeq fail
	bita #64
	jeq fail
	rts
L4:	rts

; Signed A >= 64.
Test5:
	cmpa #64
	blt L5
	ldab other
	bita #128
	jne fail
	bita #64
	jeq fail
	rts
L5:	rts

; Signed B < -64.
Test6:
	cmpb #192
	bge L6
	ldaa other
	bitb #128
	jeq fail
	bitb #64
	jne fail
	rts
L6:	rts

; Signed A > 63.
Test7:
	cmpa #63
	ble L7
	ldab other
	bita #128
	jne fail
	bita #64
	jeq fail
	rts
L7:	rts

; Signed B <= -65.
Test8:
	cmpb #191
	bgt L8
	ldaa other
	bitb #128
	jeq fail
	bitb #64
	jne fail
	rts
L8:	rts

; Equality boundary is included in <=.
Test9:
	anda #63
	cmpa #63
	bhi fail
	ldab other
	cmpa #63
	jeq unknown
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
