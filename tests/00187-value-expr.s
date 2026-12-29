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
; CBA: both bytes describe SP high.
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L1
	rts
L1:
	ldaa ptr+2
	ldab ptr
	cba
	jne fail
	jvs fail
	jcs fail
	rts

; CMP: both bytes describe SP low.
Test2:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L2
	rts
L2:
	ldab ptr+3
	cmpb ptr+1
	jne fail
	jmi fail
	jcs fail
	rts

; SUB: equal SP high bytes.
Test3:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L3
	rts
L3:
	ldaa ptr+2
	suba ptr
	jne fail
	jvs fail
	jcs fail
	rts

; EOR: equal SP low bytes.
Test4:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L4
	rts
L4:
	ldab ptr+3
	eorb ptr+1
	jne fail
	jmi fail
	rts

; CPX: both bytes describe SP.
Test5:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L5
	rts
L5:
	cpx ptr+2
	jne fail
	jmi fail
	jvs fail
	rts

; Different bytes of SP need not match.
Test6:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L6
	rts
L6:
	ldaa ptr+2
	cmpa ptr+1
	jne unknown
	rts

; SBC: equal SP low bytes, unknown carry.
Test7:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L7
	rts
L7:
	ldab ptr+3
	sbcb ptr+1
	jvs fail
	jne unknown
	rts

; Different SP offsets need not match.
Test8:
	sts ptr
	tsx
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L8
	rts
L8:
	cpx ptr+2
	jeq unknown
	rts

; Both paths preserve SP equality.
Test9:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L9
	staa ptr+4
L9:
	ldaa ptr+2
	cmpa ptr
	jne fail
	rts

; One path overwrites the saved SP high byte.
Test10:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L10
	staa ptr+2
L10:
	ldaa ptr+2
	cmpa ptr
	jne unknown
	rts

; Loop: SP equality survives the back edge.
Test11:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L11
	rts
L11:
	ldaa ptr+2
	cmpa ptr
	jne fail
	ins
	des
	decb
	bne L11
	rts

; Loop: the back edge breaks SP equality.
Test12:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	ldaa other
	lds ptr
	bpl L12
	rts
L12:
	ldaa ptr+2
	cmpa ptr
	jne unknown
	inc ptr+2
	decb
	bne L12
	rts

; Full Value table: saved SP values remain.
Test13:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	inc ptr+4
	inc ptr+5
	inc ptr+6
	inc ptr+7
	ldaa other
	lds ptr
	bpl L13
	rts
L13:
	ldaa ptr+2
	cmpa ptr
	jne fail
	rts

; Full Value table: saved SP values may be discarded.
Test14:
	sts ptr
	tsx
	dex
	stx ptr+2
	ldx ptr
	inc ptr+4
	inc ptr+5
	inc ptr+6
	inc ptr+7
	inc ptr+8
	ldaa other
	lds ptr
	bpl L14
	rts
L14:
	ldaa ptr+2
	cmpa ptr
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
