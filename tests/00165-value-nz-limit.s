; Memory-only tests must not evict A, B or X.
	ldaa #127
	ldab #42
	ldx #$1234
	tst buf
	tst buf+1
	tst buf+2
	tst buf+3
	tst buf+4
	tst buf+5
	tst buf+6
	bne L1
	ldaa buf+6
	jne fail
	ldaa #127
L1:	cmpa #127
	jne fail
	cmpb #42
	jne fail
	cpx #$1234
	jne fail

; Allocate a new memory value on a comparison edge.
	cmpa next
	bcc L2
	ldaa next
	jpl fail
L2:	cmpb #42
	jne fail
	cpx #$1234
	jne fail

	ldaa buf
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
