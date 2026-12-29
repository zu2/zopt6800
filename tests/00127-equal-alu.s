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
; CMP: A == [value].
	ldaa value
	cmpa value
	jne fail
	jmi fail
	jvs fail
	jcs fail
	ldaa value
	tsta
	jeq unknown
	rts

; CMP: same symbolic byte.
Test2:
	ldab #<symbol
	cmpb #<symbol
	jne fail
	jcs fail
	rts

; CBA/SBA: A == B.
Test3:
	ldaa value
	tab
	cba
	jne fail
	jmi fail
	jvs fail
	jcs fail
	sba
	jne fail
	tstb
	jeq unknown
	rts

; SUB/EOR: equal operands.
Test4:
	ldab value
	subb value
	jne fail
	jcs fail
	jvs fail
	ldab #0
	rts

Test5:
	ldaa #>symbol
	sec
	eora #>symbol
	jne fail
	jcc fail
	jmi fail
	rts

; SBC: C=0 and C=1.
Test6:
	ldaa value
	clc
	sbca value
	jne fail
	jcs fail
	jvs fail
	rts

Test7:
	ldab value
	sec
	sbcb value
	jeq fail
	jcc fail
	jpl fail
	jvs fail
	rts

; SBC: unknown C.
Test8:
	ldaa value
	sbca value
	jvs unknown
	jeq unknown
	rts

; BIT/AND: either operand is zero.
Test9:
	ldaa value
	sec
	bita #0
	jne fail
	jmi fail
	jcc fail
	tsta
	jeq unknown
	rts

Test10:
	clra
	sec
	bita value
	jne fail
	jcc fail
	rts

Test11:
	clrb
	stab zero
	ldaa value
	anda zero
	jne fail
	rts

; OR: either operand is 255.
Test12:
	ldaa #255
	oraa value
	jpl fail
	jeq fail
	rts

Test13:
	ldaa #255
	staa ones
	ldab value
	orab ones
	jpl fail
	jeq fail
	rts

; CPX: equal symbolic word, C unchanged.
Test14:
	ldx #symbol+2
	sec
	cpx #symbol+2
	jne fail
	jmi fail
	jvs fail
	jcc fail
	rts

; CPX: X == [ptr].
Test15:
	ldx ptr
	clc
	cpx ptr
	jne fail
	jmi fail
	jvs fail
	jcs fail
	rts

; A store breaks equality.
Test16:
	ldaa value
	stab value
	cmpa value
	jne unknown
	rts

; INCB separates B from A.
Test17:
	ldaa value
	tab
	incb
	cba
	jne unknown
	rts

; CPX: a store overwrites one byte.
Test18:
	ldx ptr
	stab ptr+1
	cpx ptr
	jne unknown
	rts

; CPX: different expressions.
Test19:
	ldx #symbol
	cpx #symbol+1
	jne unknown
	rts

fail:
	staa error
	rts

unknown:
	stab result
	rts
