	.export Test2
	.export Test3
	.export Test4
	dex
	incb
	dex
	inx
	inx
	stx result
	rts

Test2:
	dex
	ldab 0,x
	inx
	stx result
	rts

Test3:
	dex
	tpa
	inx
	stx result
	rts

Test4:
	dex
;@opt off
	nop
;@opt on
	inx
	stx result
	rts
