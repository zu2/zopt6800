	tsx
	stab	0,x
	staa	_foo
	ldab	0,x
	clra

	.code
	tsx
	psha
	stab	_foo
	staa	0,x
	ldab	_foo
	clra

	.code
	tsx
	ins
	stab	_foo
	staa	1,x
	ldab	_foo
	clra

	.code
	tsx
	ins
	stab	_foo
	staa	0,x
	ldab	_foo
	clra

	.code
	ldx	_ptr
	stab	_foo
	staa	0,x
	ldab	_foo
	clra
