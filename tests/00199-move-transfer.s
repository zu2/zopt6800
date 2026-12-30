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
; Move across an X change to a direct destination.
	ldaa _foo
	staa _saved
	ldx #_bar
	tpa
	ldab _foo
	stab _dst
	clrb
	rts

; The indexed destination changes with X.
Test2:
	ldaa _foo
	staa _saved
	ldx #_bar
	tpa
	ldab _foo
	stab 0,x
	clrb
	rts

; The indexed source changes with X.
Test3:
	ldx #_foo
	ldaa 0,x
	staa _saved
	inx
	tpa
	ldab 0,x
	stab _dst
	clrb
	rts

; The destination is read through the new X.
Test4:
	ldaa _foo
	staa _saved
	ldx #_dst
	ldaa 0,x
	staa _saved2
	ldab _foo
	stab _dst
	clrb
	rts

; Absolute reads may be I/O.
Test5:
	ldaa $8000
	staa _saved
	ldx #_bar
	tpa
	ldab $8000
	stab _dst
	clrb
	rts

; X returns to the original destination.
Test6:
	ldx #_bar
	ldaa _foo
	staa _saved
	inx
	tpa
	dex
	ldab _foo
	stab 0,x
	clrb
	rts

; The source is written after B already has its value.
Test7:
	ldab #$12
	stab _saved
	incb
	ldx #$1234
	stx _src
	ldaa _src
	staa _dst
	clra
	rts

; The new source value differs from the earlier B.
Test8:
	ldab #$12
	stab _saved
	incb
	ldx #$5634
	stx _src
	ldaa _src
	staa _dst
	clra
	rts

; Absolute stores may be I/O.
Test9:
	ldaa _foo
	staa _saved
	ldx #_bar
	tpa
	ldab _foo
	stab $8000
	clrb
	rts

; Indexed stores to an absolute address may be I/O.
Test10:
	ldaa _foo
	staa _saved
	ldx #$8000
	tpa
	ldab _foo
	stab 0,x
	clrb
	rts

; Do not move across an I/O read.
Test11:
	ldaa _foo
	staa _saved
	ldx #$8000
	ldaa 0,x
	staa _saved2
	ldab _foo
	stab _dst
	clrb
	rts
