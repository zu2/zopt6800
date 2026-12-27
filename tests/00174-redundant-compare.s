; CMPA / Bxx / INS / CMPA.
	cmpa #42
	bcs L1
	ins
	cmpa #42
	bne fail
	staa result
L1:	rts

	cmpb #42
	cmpb #$2a
	rts

	cba
	ins
	cba
	bne fail
	rts

; CPX does not write C.
	cpx #$1234
	sec
	cpx #$1234
	bne fail
	rts

	bita #32
	bne L2
	ins
	bita #32
	jne fail
L2:	rts

	tst value
	ins
	tst value
	rts

; Z changes, C does not.
	cmpa #42
	inx
	cmpa #42
	adcb #0
	rts

; Z is live after CMPA.
	cmpa #42
	inx
	cmpa #42
	beq fail
	rts

; At least one CMPA restores Z.
	cmpa #42
	inx
	cmpa #42
	cmpa #42
	beq fail
	rts

; BGE survives CMPA with unchanged operands.
	cmpa #42
	bge L3
	rts
L3:	ins
	cmpa #42
	jlt fail
	rts

; Both paths preserve CMPA.
	cmpa #42
	bcs L4
	ins
L4:	cmpa #42
	bne fail
	rts

; C changes on one path.
	cmpa #42
	bcs L6
	sec
L6:	cmpa #42
	bcs fail
	rts

; One path changes A.
	cmpa #42
	bcs L5
	pula
L5:	cmpa #42
	bne fail
	rts

	cba
	bne fail
	pulb
	cba
	rts

	cmpa value
	bne fail
	stab value
	cmpa value
	rts

	cmpa 0,x
	bne fail
	inx
	cmpa 0,x
	rts

; INS releases a stack location.
	tsx
	cmpa 0,x
	bne fail
	ins
	cmpa 0,x
	rts

; CPX reads two bytes.
	cpx ptr
	bne fail
	stab ptr+1
	cpx ptr
	rts

; Numeric absolute addresses are not tracked.
	cmpa $8000
	ins
	cmpa $8000
	rts

fail:	staa error
	rts
