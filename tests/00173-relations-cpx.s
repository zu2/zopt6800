	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
; BGT allows XH == $7f when XL differs.
	cpx #$7f00
	bgt L1
	rts
L1:	ins
	stx ptr
	ldaa ptr
	cmpa #127
	jne fail
	rts

; BLE and BNE imply BLT, including CPX.
Test2:
	cpx #$c000
	ble L2
	rts
L2:	ins
	beq L3
	stx ptr
	ldaa ptr
	bita #128
	jeq fail
	bita #64
	jne fail
L3:	rts

; C is independent of CPX.
Test3:
	sec
	cpx #$4000
	bge L4
	rts
L4:	ins
	jcc fail
	jlt fail
	rts

; CLV discards N/V relation.
Test4:
	cpx #$8000
	bge L5
	rts
L5:	clv
	jlt unknown
	rts

; CPX relation survives join.
Test5:
	cpx #$7f00
	blt unknown
	bcs L6
	ins
L6:	ins
	stx ptr
	ldaa ptr
	cmpa #127
	jne fail
	rts

; BGT with equal low bytes: XH > $3f.
Test6:
	ldab #0
	stab ptr+1
	ldx ptr
	cpx #$3f00
	bgt L7
	rts
L7:	stx ptr
	ldaa ptr
	bita #64
	jeq fail
	rts

; BGT with unequal low bytes: XH >= $3f.
Test7:
	ldab #1
	stab ptr+1
	ldx ptr
	cpx #$3f00
	bgt L8
	rts
L8:	stx ptr
	ldaa ptr
	bita #64
	jeq unknown
	rts

; BLE with unequal low bytes: XH < $c0.
Test8:
	ldab #1
	stab ptr+1
	ldx ptr
	cpx #$c000
	ble L9
	rts
L9:	stx ptr
	ldaa ptr
	bita #64
	jne fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
