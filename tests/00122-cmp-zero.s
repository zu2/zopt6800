	cmpa #0
	tpa
	rts

	cmpb #$00
	adca #0
	rts

	cmpa #>255
	bge L1
	incb
L1:	rts

	cmpb #1-1
	bhi L2
	inca
L2:	rts

	ldaa buf
	cmpa #0
	beq L3
	incb
L3:	clra
	rts

	cmpa #1
	cmpb #<symbol
	cmpa 0,x
	cmpb #0 ;@keep
;@opt off
	cmpa #0
;@opt on
	rts

	tab
	tsta
	tstb
	beq L4
	inca
L4:	psha
	clra
	rts

	stab buf
	bitb #1
	tstb
	beq L5
	inca
L5:	psha
	clra
	rts

	ldaa #1
	cmpa #0
	beq L6
	incb
L6:	rts
