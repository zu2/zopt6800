	.export Test2
	.export Test3
	.export Test4
	.export Test5
	tab
	tba
	rts

Test2:
	tba
	tab
	rts

Test3:
	tab
	cmpa #1
	tba
	beq L1
	incb
L1:	rts

Test4:
	sec
	tstb
	tstb
	adca #0
	rts

Test5:
	tsx
	psha
	txs
	rts
