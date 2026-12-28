; An absolute address through X may be I/O.
	ldx #$8000
	ldaa 0,x
	ldaa 0,x
	rts

	ldx #$8000
	stab 0,x
	stab 0,x
	ldab 0,x
	rts

	ldx #$8000
	cmpb 0,x
	cmpb 0,x
	cpx 0,x
	cpx 0,x
	rts

; X becomes known on the comparison edge.
	stab 0,x
	cpx #$8000
	bne L1
	ldab 0,x
	clra
	rts
L1:	rts

; $FFFF + 1 wraps to zero.
	ldx #$ffff
	stab 1,x
	ldab 1,x
	cmpb 1,x
	cmpb 1,x
	rts

; The second byte of STX at $FFFF is at zero.
	ldx #$fffe
	stx 1,x
	ldab 2,x
	ldab 2,x
	rts
