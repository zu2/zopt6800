; Same Value, including 16-bit registers.
	stab foo
	stab foo
	rts

	ldaa foo
	staa foo
	rts

	stx foo
	stx foo
	rts

	sts foo
	sts foo
	rts

; Overwritten stores, including multiple candidates.
	stab foo
	staa foo
	rts

	stab foo
	staa foo
	stab foo
	rts

	tsx
	stab 6,x
	staa 6,x
	rts

; Both bytes must be overwritten.
	stx foo
	stab foo
	rts

	stx foo
	stab foo
	staa foo+1
	rts

	stab foo+1
	stx foo
	rts

	tsx
	sts 6,x
	staa 6,x
	stab 7,x
	rts

; An intervening store to a different byte does not hide the overwrite.
	stab foo
	staa foo+1
	staa foo
	rts

; A read, stack/index change or call can prevent removal.
	stab foo
	inc foo
	rts

	stx foo
	stab foo
	ldaa foo+1
	stab foo+1
	rts

	stab foo
	ldaa bar
	staa foo
	rts

	tsx
	stab 0,x
	inx
	staa 0,x
	rts

	stab foo
	jsr func
	staa foo
	rts

; A store may be needed for its CCR.
	stab foo
	bmi L1
	staa foo
L1:	rts

; A redundant store must still restore live flags.
	cmpb #1
	stab foo
	stab foo
	beq L3
	clra
L3:	rts

; At least one store must remain in a loop.
L2:	stab foo
	stab foo
	deca
	bne L2
	rts

; Numeric absolute addresses may be I/O.
	stab $8000
	stab $8000
	staa $8000
	rts

	ldx #$8000
	stab 0,x
	stab 0,x
	staa 0,x
	rts

	ldx #$ffff
	stab 1,x
	staa 1,x
	rts

	ldx #$8000
	sts 0,x
	sts 0,x
	rts

; An I/O access may alias symbolic memory.
	stab foo
	ldaa $8000
	staa foo
	rts
