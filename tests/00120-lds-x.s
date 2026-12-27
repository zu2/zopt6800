	ldx	@bp
	stx	@bp
	lds	@bp
	ins
	tsx
	ldx	0,x
	rts

	ldx	@bp
	stx	saved
	stab	@bp+1
	lds	@bp
	tsx
	ldx	0,x
	rts

	stx	2,x
	lds	2,x
	tsx
	ldx	0,x
	rts
