	.export Test2
	.export Test3
	ldx	@bp
	stx	@bp
	lds	@bp
	ins
	tsx
	ldx	0,x
	rts

Test2:
	ldx	@bp
	stx	saved
	stab	@bp+1
	lds	@bp
	tsx
	ldx	0,x
	rts

Test3:
	stx	2,x
	lds	2,x
	tsx
	ldx	0,x
	rts
