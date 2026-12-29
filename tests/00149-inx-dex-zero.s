	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
; XH=0, XL unknown: X+1 is never zero.
	clra
	staa ptr
	ldx ptr
	inx
	jeq fail
	rts

; XH=255, XL unknown: X+1 may be zero.
Test2:
	ldaa #255
	staa ptr
	ldx ptr
	inx
	jeq unknown
	rts

; XH=0, XL unknown: X-1 may be zero.
Test3:
	clra
	staa ptr
	ldx ptr
	dex
	jeq unknown
	rts

; XL=255, XH unknown: INX clears XL but Z is unknown.
Test4:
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
Test5:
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
Test6:
	staa ptr
	staa ptr+1
	ldx ptr
	dex
	jeq fail
	rts

; XH=XL: X may be 65535.
Test7:
	staa ptr
	staa ptr+1
	ldx ptr
	inx
	jeq unknown
	rts

; Exact wraparound.
Test8:
	ldx #65535
	inx
	jne fail
	dex
	jeq fail
	rts

Test9:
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
