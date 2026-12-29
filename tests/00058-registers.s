	.export Test2
	.export Test3
	ldab #10
	stab _foo
	tba
	incb
	staa _bar
	inc _foo
	tsx
	ldab 3,x
	ins
	ldx 2,x
	stx _p
	stab _p+1
	txs
	psha
	pulb
	jsr _f
	rts
Test2:
	ldaa _m
	tab
	staa _n
	ldab _n
	clra
	staa _a
	ldab _a
	bne L1
	nop
L1:	nop
	ldx _ptr
	stx 2,x
	staa 3,x
	ldaa _x
	stab 0,x
	ldaa _y
;@opt off
	tab
;@opt on
	rts
Test3:
	ldaa #255
	inca
	deca
	staa _v
	stab _v+1
	ldaa _v
	ldx _v
	sts _v
	rts
