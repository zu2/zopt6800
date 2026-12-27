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
	tsx
	inx
	txs
	dex
	inx
	tsx
	stx result
	rts

; Retain symbolic expressions across INX and DEX.
	ldx #foo+255
	inx
	ldx #foo+256
	stx result
	dex
	ldx #foo+255
	stx result
	rts

fail:	staa error
	rts
