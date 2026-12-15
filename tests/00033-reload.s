	staa value
	ldaa value
	stab value
	ldab value ; saved
	stx ptr
	ldx ptr

	ldab #10
	pshb
	clc
	ldab #10
	ldab #11
	pshb
	ldab #11

	ldaa value
	bita #1
; comment
	ldaa value
L1:
	ldaa value
	jsr func
	ldaa value
;@opt off
	ldaa value
;@opt on
	ldaa value
	bita #1
	ldaa value ;@keep
