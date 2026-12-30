	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
; Keep active stack bytes after TXS.
	tsx
	ldab 2,x
	inx
	txs
	ldaa 1,x
	rts

; Keep active symbolic stack bytes after LDS.
Test2:
	lds #buf
	ldab buf+2
	lds #buf+1
	ldaa buf+2
	rts

; Released stack bytes must not be reused.
Test3:
	lds #buf
	ldab buf+1
	lds #buf+1
	ldaa buf+1
	rts

; Changing X does not affect a direct store.
Test4:
	stab foo
	ldx #bar
	staa foo
	rts

; The two indexed stores address the same byte.
Test5:
	tsx
	stab 2,x
	inx
	staa 1,x
	rts

; A read through the new X prevents removal.
Test6:
	tsx
	stab 2,x
	clrb
	stab 3,x
	inx
	ldab 1,x
	staa 1,x
	rts

; LDX reads both bytes before changing X.
Test7:
	stx foo
	ldx #bar
	stx foo+2
	ldx foo
	staa foo
	stab foo+1
	rts

; Both bytes are overwritten across X changes.
Test8:
	tsx
	stx 2,x
	inx
	staa 1,x
	inx
	stab 1,x
	rts

; SP changes still stop the scan.
Test9:
	stab foo
	des
	staa foo
	rts

; X can point to I/O after changing.
Test10:
	stab foo
	ldx #$8000
	ldab 0,x
	staa foo
	rts
