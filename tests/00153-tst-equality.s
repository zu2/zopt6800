; TST establishes Z for A.
	ldaa value
	tst value
	bne L1
	ldaa #0
	staa result
L1:	rts

; TST establishes N for B.
	ldab value
	tst value
	bpl L2
	bitb #128
	jeq fail
L2:	rts

; TST XH establishes N for X.
	ldx ptr
	tst ptr
	bpl L3
	cpx #0
	jpl fail
L3:	rts

; TST XH establishes Z for X when XL=0.
	clra
	staa ptr+1
	ldx ptr
	tst ptr
	bne L4
	ldx #0
	stx result
L4:	rts

; TST XL establishes Z for X when XH=0.
	clra
	staa ptr
	ldx ptr
	tst ptr+1
	bne L5
	ldx #0
	stx result
L5:	rts

; Unknown XL: TST XH does not establish Z for X.
	ldx ptr
	tst ptr
	bne L6
	ldx #0
	stx result
L6:	rts

; TST XL does not establish N for X.
	ldx ptr
	tst ptr+1
	bpl L7
	cpx #0
	jpl unknown
L7:	rts

; XH=XL: testing either byte establishes Z for X.
	staa ptr
	staa ptr+1
	ldx ptr
	tst ptr+1
	bne L8
	ldx #0
	stx result
L8:	rts

; TST leaves the load/store equality intact.
	tsx
	ldab 0,x
	tst 0,x
	clc
	ldab 0,x
	beq L9
	stab result
L9:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
