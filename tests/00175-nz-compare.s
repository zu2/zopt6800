	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
	.export Test11
	.export Test12
	.export Test13
	.export Test14
	.export Test15
	.export Test16
; N=1 -> Z=0 (same byte).
	ldaa value
	bmi L1
	rts
L1:	jeq fail
	rts

; Z=1 -> N=0.
Test2:
	ldab value
	beq L2
	rts
L2:	jmi fail
	rts

; N describes A, Z describes XL (XH=0 after DEX).
Test3:
	clra
	staa ptr
	ldab value
	orab #1
	stab ptr+1
	ldx ptr
	ldaa other
	dex
	bmi L3
	rts
L3:	jeq unknown
	rts

Test4:
	ldaa value
	inx
	beq L4
	rts
L4:	jmi unknown
	rts

; X: N tests XH, Z tests XH:XL.
Test5:
	ldx ptr
	bmi L5
	rts
L5:	jeq fail
	rts

Test6:
	ldx ptr
	beq L6
	rts
L6:	jmi fail
	rts

; N describes old X.
Test7:
	ldx ptr
	inx
	bmi L7
	rts
L7:	jeq unknown
	rts

; SP.
Test8:
	lds ptr
	bmi L8
	rts
L8:	jeq fail
	rts

Test9:
	lds ptr
	beq L9
	rts
L9:	jmi fail
	rts

; N describes SP, Z describes X.
Test10:
	lds ptr
	inx
	bmi L10
	rts
L10:	jeq unknown
	rts

; BLS and N=1 -> C=1 -> B < 128.
Test11:
	cmpb #128
	ldaa value
	bls L11
	rts
L11:	bmi L12
	rts
L12:	bitb #128
	jne fail
	rts

; N and Z describe memory.
Test12:
	cmpb #128
	inc value
	bls L13
	rts
L13:	bmi L14
	rts
L14:	bitb #128
	jne fail
	rts

; N and Z describe X.
Test13:
	cmpb #128
	ldx ptr
	bls L15
	rts
L15:	bmi L16
	rts
L16:	bitb #128
	jne fail
	rts

; N and Z describe SP.
Test14:
	cmpb #128
	lds ptr
	bls L17
	rts
L17:	bmi L18
	rts
L18:	bitb #128
	jne fail
	rts

; Different values: C may still be zero.
Test15:
	cmpb #128
	ldaa value
	inx
	bls L19
	rts
L19:	bmi L20
	rts
L20:	bitb #128
	jne unknown
	rts

; C=1 -> 127 < [value].
Test16:
	ldaa #127
	cmpa value
	ldab other
	bls L21
	rts
L21:	bmi L22
	rts
L22:	ldaa value
	jpl fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
