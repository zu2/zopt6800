	ldx _ptr
	ldab 2,x
	ldaa 1,x
	pshb
	psha
	ldab 2,x
	ldaa 1,x
	pula
	ldab 2,x
	pulb
	tsx
	stab 0,x
	staa 1,x
	ins
	ldab 0,x
	psha
	ldab 0,x
	ldaa 1,x
	lds @bp
	ldaa 1,x
	rts
