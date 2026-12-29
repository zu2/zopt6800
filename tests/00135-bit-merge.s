	.export Test2
	.export Test3
	.export Test4
; A=4 or A=5.
	tstb
	beq L1
	ldaa #4
	bra L2
L1:	ldaa #5
L2:	ldab other
	bita #4
	jeq fail
	bita #2
	jne fail
	bita #1
	jeq unknown
	rts

; Both paths retain A=B and a clear sign bit.
Test2:
	tsta
	bmi L3
	anda #127
	tab
	bra L4
L3:	andb #127
	tba
L4:	cba
	jne fail
	bitb #128
	jne fail
	rts

; One path changes B.
Test3:
	anda #127
	tab
	bita #1
	beq L5
	incb
L5:	cba
	jeq unknown
	rts

; Back edge loses a known bit.
Test4:
	clra
L6:	bita #1
	bne L7
	oraa #1
	bra L6
L7:	staa result
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
