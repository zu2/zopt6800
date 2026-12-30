	.export Test2
	.export Test3
	.export Test4
; INX preserves N=V=C=1, even with unknown carry.
	ldaa #1
	staa ptr
	ldx ptr
	ldab #127
	incb
	sec
	inx
	jpl fail
	jvc fail
	jcc fail
	jeq fail
	rts

; DEX preserves N=V=C=0, even with unknown borrow.
Test2:
	ldaa #2
	staa ptr
	ldx ptr
	clrb
	dex
	jmi fail
	jvs fail
	jcs fail
	jeq fail
	rts

; INX and DEX preserve SP-relative expressions.
Test3:
	tsx
	inx
	txs
	dex
	inx
	tsx
	stx result
	rts

; Retain symbolic expressions across INX and DEX.
Test4:
	ldx #foo+255
	inx
	ldx #foo+256
	stx result+2
	dex
	ldx #foo+255
	stx result+4
	rts

fail:	staa error
	rts
