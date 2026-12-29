	.export Test2
	.export Test3
	.export Test4
	.export Test5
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
Test2:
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
Test3:
	staa buf
	staa buf+1
	pula
	ldaa buf
	cmpa buf+1
	jne fail
	staa result
	rts

; Symbolic byte expressions survive in memory.
Test4:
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
Test5:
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
