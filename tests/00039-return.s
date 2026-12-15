	ldab buf
	tstb
	jsr other
	ldab buf
	tstb
	bsr func
	stab buf
	inx
	ldab buf
	rts
func:
	ldab buf
	tstb
	rts
