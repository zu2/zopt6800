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
; CMPA / Bxx / INS / CMPA.
	cmpa #42
	bcs L1
	ins
	cmpa #42
	bne fail
	staa result
L1:	rts

Test2:
	cmpb #42
	cmpb #$2a
	rts

Test3:
	cba
	ins
	cba
	bne fail
	rts

; CPX does not write C.
Test4:
	cpx #$1234
	sec
	cpx #$1234
	bne fail
	rts

Test5:
	bita #32
	bne L2
	ins
	bita #32
	jne fail
L2:	rts

Test6:
	tst value
	ins
	tst value
	rts

; Z changes, C does not.
Test7:
	cmpa #42
	inx
	cmpa #42
	adcb #0
	rts

; Z is live after CMPA.
Test8:
	cmpa #42
	inx
	cmpa #42
	beq fail
	rts

; At least one CMPA restores Z.
Test9:
	cmpa #42
	inx
	cmpa #42
	cmpa #42
	beq fail
	rts

; BGE survives CMPA with unchanged operands.
Test10:
	cmpa #42
	bge L3
	rts
L3:	ins
	cmpa #42
	jlt fail
	rts

; Both paths preserve CMPA.
Test11:
	cmpa #42
	bcs L4
	ins
L4:	cmpa #42
	bne fail
	rts

; C changes on one path.
Test12:
	cmpa #42
	bcs L6
	sec
L6:	cmpa #42
	bcs fail
	rts

; One path changes A.
Test13:
	cmpa #42
	bcs L5
	pula
L5:	cmpa #42
	bne fail
	rts

Test14:
	cba
	bne fail
	pulb
	cba
	rts

Test15:
	cmpa value
	bne fail
	stab value
	cmpa value
	rts

Test16:
	cmpa 0,x
	bne fail
	inx
	cmpa 0,x
	rts

; INS releases a stack location.
Test17:
	tsx
	cmpa 0,x
	bne fail
	ins
	cmpa 0,x
	rts

; CPX reads two bytes.
Test18:
	cpx ptr
	bne fail
	stab ptr+1
	cpx ptr
	rts

; Numeric absolute addresses are not tracked.
Test19:
	cmpa $8000
	ins
	cmpa $8000
	rts

fail:	staa error
	rts
