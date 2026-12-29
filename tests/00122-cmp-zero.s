	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	cmpa #0
	tpa
	rts

Test2:
	cmpb #$00
	adca #0
	rts

Test3:
	cmpa #>255
	bge L1
	incb
L1:	rts

Test4:
	cmpb #1-1
	bhi L2
	inca
L2:	rts

Test5:
	ldaa buf
	cmpa #0
	beq L3
	incb
L3:	clra
	rts

Test6:
	cmpa #1
	cmpb #<symbol
	cmpa 0,x
	cmpb #0 ;@keep
;@opt off
	cmpa #0
;@opt on
	rts

Test7:
	tab
	tsta
	tstb
	beq L4
	inca
L4:	psha
	clra
	rts

Test8:
	stab buf
	bitb #1
	tstb
	beq L5
	inca
L5:	psha
	clra
	rts

Test9:
	ldaa #1
	cmpa #0
	beq L6
	incb
L6:	rts
