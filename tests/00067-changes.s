	tab
	tba
	rts

	tba
	tab
	rts

	tab
	cmpa #1
	tba
	beq L1
	incb
L1:	rts

	sec
	tstb
	tstb
	adca #0
	rts

	tsx
	psha
	txs
	rts
