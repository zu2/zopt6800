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
	clra
	staa ptr
	lds ptr
	des
	sts saved
	ldaa saved
	jmi unknown
	rts

; STS and LDS share memory values.
	lds ptr
	ldx ptr
	sts saved
	cpx saved
	jne fail
	rts

; STS propagates N/Z back to memory.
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
	lds ptr
	bpl L2
	ldaa ptr
	jpl fail
	ldab ptr+1
	jpl unknown
L2:	rts

; LDS indexed operand, X unchanged.
	stx 2,x
	lds 2,x
	sts saved
	cpx saved
	jne fail
	rts

; SP changes, N still describes old SH.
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
	lds ptr
	ldab value
	ins
	beq L4
	rts
L4:	sts saved
	jeq unknown
	rts

; SP symbol + offset.
	lds #frame+1
	des
	sts saved
	ldx saved
	cpx #frame
	jne fail
	rts

	ldx #frame+1
	txs
	sts saved
	ldx saved
	cpx #frame
	jne fail
	rts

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
	lds #$1234
	sts saved
	clr saved
	tsx
	cpx #$1235
	jne fail
	rts

; Unknown SP after call.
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
