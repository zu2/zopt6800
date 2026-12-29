	.export Test2
	.export Test3
; A back edge makes BNE reachable after the first iteration.
	clr buf
	clr buf+1
L1:	tst buf
	bne L2
	inc buf
	bra L1
L2:	tst buf+1
	jne fail
	rts

; Equality between two memory bytes survives a loop.
Test2:
	staa buf
	staa buf+1
	pula
L3:	decb
	bne L3
	ldaa buf
	cmpa buf+1
	jne fail
	staa result
	rts

; Equality is lost on the back edge.
Test3:
	staa buf
	staa buf+1
	pula
L4:	ldaa buf
	cmpa buf+1
	bne L5
	inc buf+1
	bra L4
L5:	staa result
	rts

fail:	staa error
	rts
