; XH=0, XL unknown: X+1 is never zero.
	clra
	staa ptr
	ldx ptr
	inx
	jeq fail
	rts

; XH=255, XL unknown: X+1 may be zero.
	ldaa #255
	staa ptr
	ldx ptr
	inx
	jeq unknown
	rts

; XH=0, XL unknown: X-1 may be zero.
	clra
	staa ptr
	ldx ptr
	dex
	jeq unknown
	rts

; XL=255, XH unknown: INX clears XL but Z is unknown.
	ldab #255
	stab ptr+1
	ldx ptr
	inx
	jeq unknown
	stx result
	ldab result+1
	jne fail
	rts

; XL=1, XH unknown: DEX clears XL but Z is unknown.
	ldab #1
	stab ptr+1
	ldx ptr
	dex
	jeq unknown
	stx result
	ldab result+1
	jne fail
	rts

; XH=XL: X cannot be 1.
	staa ptr
	staa ptr+1
	ldx ptr
	dex
	jeq fail
	rts

; XH=XL: X may be 65535.
	staa ptr
	staa ptr+1
	ldx ptr
	inx
	jeq unknown
	rts

; Exact wraparound.
	ldx #65535
	inx
	jne fail
	dex
	jeq fail
	rts

	ldx #1
	dex
	jne fail
	inx
	jeq fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
