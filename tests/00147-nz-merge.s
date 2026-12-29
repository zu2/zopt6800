	.export Test2
	.export Test3
	.export Test4
	.export Test5
; Both paths: A=B and N/Z match A and B.
	tab
	bcs L1
	staa first
	bra L2
L1:	stab second
L2:	clc
	jsr read_c
	tsta
	beq L3
	stab result
L3:	rts

; A=B only on one path, but N/Z match A on both.
Test2:
	tab
	bcs L4
	stab first
	bra L5
L4:	pulb
	staa second
L5:	clc
	jsr read_c
	tsta
	beq L6
	stab result
L6:	rts

; N/Z do not match A on one path.
Test3:
	tab
	bcs L7
	staa first
	bra L8
L7:	pula
	stab second
L8:	clc
	tsta
	beq L9
	stab result
L9:	rts

; XH=A, XL=0 on both paths; N/Z originate in A or X.
Test4:
	clrb
	stab ptr+1
	ldaa ptr
	ldx ptr
	cmpb other
	bcs L10
	staa first
	bra L11
L10:	stx second
L11:	clc
	jsr read_c
	tsta
	beq L12
	stab result
L12:	rts

; Back edge changes A, so TSTA is still needed.
Test5:
	tab
	stab result
	clc
L13:	tsta
	beq L14
	pula
	bra L13
L14:	rts
