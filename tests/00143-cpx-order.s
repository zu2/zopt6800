	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
; XH >= 64, signed.
	cpx #16384
	blt L1
	stx ptr
	ldaa ptr
	bita #128
	jne fail
	bita #64
	jeq fail
	rts
L1:	rts

; XH < -64, signed.
Test2:
	cpx #49152
	bge L2
	stx ptr
	ldaa ptr
	bita #128
	jeq fail
	bita #64
	jne fail
	rts
L2:	rts

; XL equal: BGT requires XH > 63.
Test3:
	ldab #16
	stab ptr+1
	ldx ptr
	cpx #16144
	ble L3
	stx ptr
	ldaa ptr
	bita #128
	jne fail
	bita #64
	jeq fail
	rts
L3:	rts

; XL unequal and smaller: BGT also allows XH equality.
Test4:
	ldab #15
	stab ptr+1
	ldx ptr
	cpx #16
	ble L4
	stx ptr
	ldaa ptr
	bita #128
	jne fail
	tsta
	jeq unknown
	rts
L4:	rts

; XL unequal: BLE requires XH < 64.
Test5:
	anda #127
	staa ptr
	ldab #15
	stab ptr+1
	ldx ptr
	cpx #16400
	bgt L5
	stx ptr
	ldaa ptr
	bita #64
	jne fail
	rts
L5:	rts

; XL unknown: BLE also allows XH equality.
Test6:
	anda #127
	staa ptr
	ldx ptr
	cpx #16400
	bgt L6
	stx ptr
	ldaa ptr
	bita #128
	jne fail
	bita #64
	jne unknown
	rts
L6:	rts

; CPX does not set C.
Test7:
	cpx #32768
	bcs L7
	rts
L7:	stx ptr
	ldaa ptr
	bita #128
	jeq unknown
	rts

; Memory operand: high-byte comparison refines A and B too.
Test8:
	anda #127
	oraa #32
	staa ptr
	andb #63
	stab ptr+2
	ldx ptr
	cpx ptr+2
	jge L8
	bita #64
	jne fail
	bitb #32
	jeq fail
	rts
L8:	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
