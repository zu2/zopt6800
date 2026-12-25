	ldaa	#7
	tab
	staa	buf
	ldx	#$1234
	jsr	save
	jsr	load
	tsx
	staa	0,x
	jsr	save
	rts
