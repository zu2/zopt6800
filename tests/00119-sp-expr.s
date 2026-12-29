	.export Test2
	tsx
	stx	@tmp
	ldaa	@tmp
	ldab	@tmp+1
	psha
	ldx	_ptr
	subb	#1
	sbca	#0
	staa	@tmp
	stab	@tmp+1
	ldx	@tmp
	tsx
	stx	_result
	ins
	rts

Test2:
	beq	L1
	ldx	@bp
	txs
	bra	L2
L1:
	tsx
L2:
	tsx
	stx	_result
	lds	@bp
	tsx
	stx	_result
	rts
