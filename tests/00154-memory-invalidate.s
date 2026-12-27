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
	tsx
	ldaa #128
	staa 0,x
	asl 0,x
	jne fail
	ldaa 0,x
	staa result
	rts

; Memory-only values are not recorded.
	clr value
	tst value
	jne unknown
	rts

; INC output is not attached to the old register value.
	clra
	staa value
	inc value
	jeq fail
	tst value
	jeq unknown
	rts

; TST must not reuse an alias invalidated by a 2-byte store.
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
