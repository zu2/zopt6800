	.export Test2
	.export Test3
	.export Test4
	.export Test5
; The PUSH may overwrite the indexed byte.
	ldx ptr
	ldab 0,x
	psha
	ldab 0,x
	ins
	clra
	rts

; The existing stack byte is not overwritten by the PUSH.
Test2:
	tsx
	ldab 0,x
	psha
	ldab 0,x
	ins
	clra
	rts

; The pushed byte and the indexed byte are the same location.
Test3:
	psha
	tsx
	ldab 0,x
	pulb
	rts

; A known symbolic stack pointer can alias a symbol.
Test4:
	lds #buf+1
	ldab buf+1
	psha
	ldab buf+1
	ins
	clra
	rts

; Numeric absolute addresses are not tracked.
Test5:
	lds #$8000
	ldaa #7
	psha
	pulb
	rts
