	stab 1,x
	staa 0,x
	ldab 1,x
	ldaa 0,x
	jsr func

	stab _g+3
	staa _g+2
	ldab _g+3
	ldaa _g+2
	rts

	stab 1,x
	staa 1,x
	ldab 1,x
	ldaa 1,x
	rts
