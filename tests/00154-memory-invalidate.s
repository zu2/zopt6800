	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; INC changes memory, not A.
	ldaa #1
	staa value
	inc value
	jeq fail
	cmpa #1
	jne fail
	ldaa value
	staa result
	rts

; DEC changes memory, not B.
Test2:
	ldab #1
	stab value
	dec value
	jne fail
	cmpb #1
	jne fail
	ldab value
	stab result
	rts

; Indexed write invalidates the old byte.
Test3:
	tsx
	ldaa #128
	staa 0,x
	asl 0,x
	jne fail
	ldaa 0,x
	staa result
	rts

; CLR records a memory-only zero.
Test4:
	clr value
	tst value
	jne unknown
	rts

; INC records a memory-only result.
Test5:
	clra
	staa value
	inc value
	jeq fail
	tst value
	jeq unknown
	rts

; TST must not reuse an alias invalidated by a 2-byte store.
Test6:
	ldaa #0
	staa value
	stx value-1
	tst value
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
