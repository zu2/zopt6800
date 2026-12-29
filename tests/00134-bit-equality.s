	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
; TAB shares partial bits and INCB separates B.
	anda #127
	tab
	incb
	bita #128
	jne fail
	bitb #128
	jne unknown
	rts

; CBA combines complementary bits.
Test2:
	anda #127
	orab #1
	cba
	jne L1
	ins
	bita #1
	jeq fail
	bitb #128
	jne fail
	sba
	jne fail
L1:	rts

; Equal masks do not imply equal values.
Test3:
	anda #127
	andb #127
	cba
	jeq unknown
	rts

; Different known bits imply unequal values.
Test4:
	anda #127
	orab #128
	cba
	jeq fail
	rts

; Stored value retains partial bits.
Test5:
	anda #127
	staa value
	ldab other
	ldab value
	bitb #128
	jne fail
	rts

; A store invalidates memory equality, not register bits.
Test6:
	anda #127
	staa value
	ldab other
	stab value
	bita #128
	jne fail
	ldaa value
	bita #128
	jne unknown
	rts

; Disjoint values with partially known bits.
Test7:
	ldaa value
	anda #1
	ldab other
	orab #254
	cba
	jeq fail
	rts

; Complementary masks and a third Value with the same number.
Test8:
	ldaa value
	anda #1
	ldab other
	andb #254
	ldx #0
	stx ptr
	cba
	jne L2
	ins
	ldaa ptr+1
	ldab #0
	stab result
L2:	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
