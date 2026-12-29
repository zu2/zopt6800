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
	.export Test17
	.export Test18
	.export Test19
	.export Test20
	.export Test21
	.export Test22
; LDS, TSX, INS, DES.
	lds #$12ff
	tsx
	cpx #$1300
	jne fail
	stx saved
	ins
	tsx
	cpx #$1301
	jne fail
	stx saved
	des
	tsx
	cpx #$1300
	jne fail
	rts

; 16-bit wrap.
Test2:
	lds #$ffff
	ins
	sts saved
	jne fail
	des
	sts saved
	jpl fail
	jeq fail
	rts

; TXS = X-1.
Test3:
	ldx #$1000
	txs
	sts saved
	ldaa saved
	cmpa #$0f
	jne fail
	ldab saved+1
	cmpb #$ff
	jne fail
	rts

; PSH/PUL change SP, not CCR.
Test4:
	lds #$1000
	clrb
	sec
	sev
	pshb
	pula
	jne fail
	jcc fail
	jvc fail
	tsx
	cpx #$1001
	jne fail
	rts

; Known high bit, no carry from SL.
Test5:
	oraa #$80
	staa ptr
	andb #$7f
	stab ptr+1
	lds ptr
	tsx
	cpx #0
	jpl fail
	rts

; Unknown carry from SL.
Test6:
	clra
	staa ptr
	lds ptr
	ins
	sts saved
	ldaa saved
	jmi fail
	jeq unknown
	rts

; Unknown borrow from SL.
Test7:
	clra
	staa ptr
	lds ptr
	des
	sts saved
	ldaa saved
	jmi unknown
	rts

; STS and LDS share memory values.
Test8:
	lds ptr
	ldx ptr
	sts saved
	cpx saved
	jne fail
	rts

; STS propagates N/Z back to memory.
Test9:
	lds ptr
	sts saved
	bne L1
	ldaa saved
	jne fail
	ldab saved+1
	jne fail
	tsx
	cpx #1
	jne fail
L1:	rts

; N describes SH only.
Test10:
	lds ptr
	bpl L2
	ldaa ptr
	jpl fail
	ldab ptr+1
	jpl unknown
L2:	rts

; LDS indexed operand, X unchanged.
Test11:
	stx 2,x
	lds 2,x
	sts saved
	cpx saved
	jne fail
	rts

; SP changes, N still describes old SH.
Test12:
	lds ptr
	sts saved
	ins
	bmi L3
	rts
L3:	ldaa saved
	jpl fail
	sts ptr
	jmi unknown
	rts

; Z from B, not SP.
Test13:
	lds ptr
	ldab value
	ins
	beq L4
	rts
L4:	sts saved
	jeq unknown
	rts

; SP symbol + offset.
Test14:
	lds #frame+1
	des
	sts saved
	ldx saved
	cpx #frame
	jne fail
	rts

Test15:
	ldx #frame+1
	txs
	sts saved
	ldx saved
	cpx #frame
	jne fail
	rts

Test16:
	lds #frame
	tsx
	inx
	txs
	sts saved
	ldx saved
	cpx #frame+1
	jne fail
	rts

; Different absolute SP, same X=SP+1.
Test17:
	tsta
	beq L5
	lds #$1000
	tsx
	bra L6
L5:	lds #$2000
	tsx
L6:	tsx
	stx result
	rts

; Same SP on both paths.
Test18:
	tsta
	beq L7
	lds #$3456
	bra L8
L7:	lds #$3456
L8:	tsx
	cpx #$3457
	jne fail
	rts

; Common high byte at a join.
Test19:
	tsta
	beq L9
	lds #$1200
	bra L10
L9:	lds #$1201
L10:	sts saved
	ldaa saved
	cmpa #$12
	jne fail
	ldab saved+1
	jeq unknown
	rts

; Z describes SP on both paths.
Test20:
	tsta
	beq L11
	lds ptr
	bra L12
L11:	lds other
L12:	bne L13
	tsx
	cpx #1
	jne fail
L13:	rts

; Overwriting saved does not change SP.
Test21:
	lds #$1234
	sts saved
	clr saved
	tsx
	cpx #$1235
	jne fail
	rts

; Unknown SP after call.
Test22:
	lds #$1234
	jsr sub
	tsx
	cpx #$1235
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
