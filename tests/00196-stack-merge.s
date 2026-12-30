	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
	.export Test11
	.export Test12
; An indexed store replaces the pushed byte.
	ldaa #7
	ldab #9
	psha
	tsx
	stab 0,x
	pula
	nop
	rts

; An unknown pointer may overwrite the pushed byte.
Test2:
	ldaa #7
	psha
	ldx ptr
	stab 0,x
	pula
	nop
	rts

; Released stack bytes are not kept.
Test3:
	ldaa #7
	psha
	ins
	des
	pulb
	nop
	rts

; Replacing SP invalidates the old stack locations.
Test4:
	ldaa #7
	psha
	ldx ptr
	txs
	pulb
	nop
	rts

; Equal values on both incoming paths, at different stack depths.
Test5:
	bcs L1
	pshb
	psha
	bra L2
L1:
	psha
L2:
	pulb
	nop
	bcs L3
	ins
L3:	rts

; The saved value is invariant around the loop.
Test6:
	ldaa #7
	psha
L4:
	pulb
	pshb
	deca
	bne L4
	pulb
	nop
	rts

; The saved value changes around the loop.
Test7:
	ldaa #1
	psha
L5:
	pulb
	incb
	pshb
	bne L5
	pulb
	nop
	rts

; Different saved values on the incoming paths.
Test8:
	ldaa #7
	ldab #9
	bcs L6
	psha
	bra L7
L6:	pshb
L7:	pula
	nop
	rts

; An absolute stack address is not tracked.
Test9:
	lds #$8000
	ldaa #7
	psha
	pulb
	nop
	rts


; A symbolic alias of a released stack byte is also forgotten.
Test10:
	lds #buf
	ldaa #7
	ldab #9
	psha
	stab buf
	ins
	des
	pula
	nop
	rts

; A store below SP is not saved for a subsequent PUL.
Test11:
	lds #buf
	ldaa #7
	staa buf
	des
	pulb
	nop
	rts

; Replacing SP also invalidates symbolic aliases.
Test12:
	lds #buf
	des
	ldaa #7
	staa buf
	lds #other
	lds #buf-1
	pulb
	nop
	rts
