	ldx	#foo+1
	ldx	#1+foo
	stx	ptr
	staa	ptr+1
	ldx	ptr
	stx	0,x
	ldx	0,x
	stx	result
	rts
