	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; An absolute address through X may be I/O.
	ldx #$8000
	ldaa 0,x
	ldaa 0,x
	rts

Test2:
	ldx #$8000
	stab 0,x
	stab 0,x
	ldab 0,x
	rts

Test3:
	ldx #$8000
	cmpb 0,x
	cmpb 0,x
	cpx 0,x
	cpx 0,x
	rts

; X becomes known on the comparison edge.
Test4:
	stab 0,x
	cpx #$8000
	bne L1
	ldab 0,x
	clra
	rts
L1:	rts

; $FFFF + 1 wraps to zero.
Test5:
	ldx #$ffff
	stab 1,x
	ldab 1,x
	cmpb 1,x
	cmpb 1,x
	rts

; The second byte of STX at $FFFF is at zero.
Test6:
	ldx #$fffe
	stx 1,x
	ldab 2,x
	ldab 2,x
	rts
