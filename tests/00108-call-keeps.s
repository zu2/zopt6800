	ldaa #1
	ldab #2
	jsr save
	stab buf
	ldab #3
	jsr load
	stab buf
	ldaa #4
	jsr other
	ldaa #5
	ldab #6
	rts
