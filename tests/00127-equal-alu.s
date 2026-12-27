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
	ldab #<symbol
	cmpb #<symbol
	jne fail
	jcs fail
	rts

; CBA/SBA: A == B.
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
	ldab value
	subb value
	jne fail
	jcs fail
	jvs fail
	ldab #0
	rts

	ldaa #>symbol
	sec
	eora #>symbol
	jne fail
	jcc fail
	jmi fail
	rts

; SBC: C=0 and C=1.
	ldaa value
	clc
	sbca value
	jne fail
	jcs fail
	jvs fail
	rts

	ldab value
	sec
	sbcb value
	jeq fail
	jcc fail
	jpl fail
	jvs fail
	rts

; SBC: unknown C.
	ldaa value
	sbca value
	jvs unknown
	jeq unknown
	rts

; BIT/AND: either operand is zero.
	ldaa value
	sec
	bita #0
	jne fail
	jmi fail
	jcc fail
	tsta
	jeq unknown
	rts

	clra
	sec
	bita value
	jne fail
	jcc fail
	rts

	clrb
	stab zero
	ldaa value
	anda zero
	jne fail
	rts

; OR: either operand is 255.
	ldaa #255
	oraa value
	jpl fail
	jeq fail
	rts

	ldaa #255
	staa ones
	ldab value
	orab ones
	jpl fail
	jeq fail
	rts

; CPX: equal symbolic word, C unchanged.
	ldx #symbol+2
	sec
	cpx #symbol+2
	jne fail
	jmi fail
	jvs fail
	jcc fail
	rts

; CPX: X == [ptr].
	ldx ptr
	clc
	cpx ptr
	jne fail
	jmi fail
	jvs fail
	jcs fail
	rts

; A store breaks equality.
	ldaa value
	stab value
	cmpa value
	jne unknown
	rts

; INCB separates B from A.
	ldaa value
	tab
	incb
	cba
	jne unknown
	rts

; CPX: a store overwrites one byte.
	ldx ptr
	stab ptr+1
	cpx ptr
	jne unknown
	rts

; CPX: different expressions.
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
