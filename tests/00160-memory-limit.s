	.export Test2
; More distinct values than MAX_VALUES.
	ldab #42
	ldx #$1234
	ldaa #1
	staa buf
	ldaa #2
	staa buf+1
	ldaa #3
	staa buf+2
	ldaa #4
	staa buf+3
	ldaa #5
	staa buf+4
	ldaa #6
	staa buf+5
	ldaa #7
	staa buf+6
	cmpa #7
	jne fail
	cmpb #42
	jne fail
	cpx #$1234
	jne fail
	tst buf+6
	jeq fail
	tst buf+4
	jeq fail
	tst buf
	jeq unknown
	rts

; Nine memory classes at a join, plus four register values.
Test2:
	ldab #18
	ldx #$5678
	tsta
	bmi L1
	pula
	staa buf
	staa buf+1
	staa buf+2
	pula
	staa buf+3
	staa buf+4
	staa buf+5
	pula
	staa buf+6
	staa buf+7
	staa buf+8
	ldaa #17
	bra L2
L1:	pula
	staa buf
	staa buf+3
	staa buf+6
	pula
	staa buf+1
	staa buf+4
	staa buf+7
	pula
	staa buf+2
	staa buf+5
	staa buf+8
	ldaa #17
L2:	tst buf
	jeq unknown
	cmpa #17
	jne fail
	cmpb #18
	jne fail
	cpx #$5678
	jne fail
	ldaa buf
	cmpa buf+1
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
