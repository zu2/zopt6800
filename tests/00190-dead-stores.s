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
	.export Test13
	.export Test14
	.export Test15
	.export Test16
	.export Test17
	.export Test18
	.export Test19
	.export L2
	.export Test21
	.export Test22
	.export Test23
	.export Test24
	.export Test25
; Same Value, including 16-bit registers.
	stab foo
	stab foo
	rts

Test2:
	ldaa foo
	staa foo
	rts

Test3:
	stx foo
	stx foo
	rts

Test4:
	sts foo
	sts foo
	rts

; Overwritten stores, including multiple candidates.
Test5:
	stab foo
	staa foo
	rts

Test6:
	stab foo
	staa foo
	stab foo
	rts

Test7:
	tsx
	stab 6,x
	staa 6,x
	rts

; Both bytes must be overwritten.
Test8:
	stx foo
	stab foo
	rts

Test9:
	stx foo
	stab foo
	staa foo+1
	rts

Test10:
	stab foo+1
	stx foo
	rts

Test11:
	tsx
	sts 6,x
	staa 6,x
	stab 7,x
	rts

; An intervening store to a different byte does not hide the overwrite.
Test12:
	stab foo
	staa foo+1
	staa foo
	rts

; A read, stack/index change or call can prevent removal.
Test13:
	stab foo
	inc foo
	rts

Test14:
	stx foo
	stab foo
	ldaa foo+1
	stab foo+1
	rts

Test15:
	stab foo
	ldaa bar
	staa foo
	rts

Test16:
	tsx
	stab 0,x
	inx
	staa 0,x
	rts

Test17:
	stab foo
	jsr func
	staa foo
	rts

; A store may be needed for its CCR.
Test18:
	stab foo
	bmi L1
	staa foo
L1:	rts

; A redundant store must still restore live flags.
Test19:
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
Test21:
	stab $8000
	stab $8000
	staa $8000
	rts

Test22:
	ldx #$8000
	stab 0,x
	stab 0,x
	staa 0,x
	rts

Test23:
	ldx #$ffff
	stab 1,x
	staa 1,x
	rts

Test24:
	ldx #$8000
	sts 0,x
	sts 0,x
	rts

; An I/O access may alias symbolic memory.
Test25:
	stab foo
	ldaa $8000
	staa foo
	rts
