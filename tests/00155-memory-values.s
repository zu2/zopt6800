; A changes, but memory retains its old value.
	ldaa #5
	staa buf
	ldaa #10
	tst buf
	jeq fail
	cmpa #10
	jne fail
	ldab buf
	cmpb #5
	jne fail
	rts

; TAB and TBA do not discard a memory-only value.
	ldaa #7
	staa buf
	ldab #9
	tba
	tab
	ldaa buf
	cmpa #7
	jne fail
	rts

; Two memory bytes remain equal without a register.
	staa buf
	staa buf+1
	pula
	ldaa buf
	cmpa buf+1
	jne fail
	staa result
	rts

; Symbolic byte expressions survive in memory.
	ldx #foo
	stx buf
	ldx #bar
	stx buf+2
	ldx buf
	cpx #foo
	jne fail
	stx result
	rts

; A partial value survives the last register overwrite.
	anda #15
	staa buf
	pula
	tst buf
	jmi fail
	ldab buf
	bitb #240
	jne fail
	rts

fail:	staa error
	rts
