	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
; A=XH: N matches, Z need not match.
	ldaa ptr
	ldx ptr
	clc
	tsta
	bmi L1
	staa result
L1:	clrb
	rts

; A=XH, unknown XL: TSTA must stay for Z.
Test2:
	ldaa ptr
	ldx ptr
	clc
	tsta
	beq L2
	staa result
L2:	rts

; A=XL, XH=0: Z matches but N need not match.
Test3:
	clrb
	stab ptr
	ldaa ptr+1
	ldx ptr
	clc
	tsta
	bmi L3
	staa result
L3:	rts

; A=XL, XH=0: Z matches. N is overwritten on both paths.
Test4:
	clrb
	stab ptr
	ldaa ptr+1
	ldx ptr
	clc
	tsta
	beq L4
	staa result
L4:	clrb
	rts

; A=XH, XL=0: N and Z match.
Test5:
	clrb
	stab ptr+1
	ldaa ptr
	ldx ptr
	clc
	tsta
	beq L5
	staa result
L5:	rts

; A=XH=XL: N and Z match.
Test6:
	staa ptr
	staa ptr+1
	ldx ptr
	clc
	jsr read_c
	tsta
	beq L6
	staa result
L6:	rts

; X changes, N/Z still match A.
Test7:
	clrb
	stab ptr+1
	ldaa ptr
	ldx ptr
	stx saved
	tsx
	clc
	tsta
	beq L7
	staa result
L7:	rts

; A changes, N/Z still match X.
Test8:
	clrb
	stab ptr+1
	ldx ptr
	ldaa ptr
	staa first
	pula
	cpx #0
	beq L8
	staa result
L8:	rts

; A=XL, unknown XH: N must not match.
Test9:
	ldaa ptr+1
	ldx ptr
	clc
	tsta
	bmi L9
	staa result
L9:	rts

; B=XL, XH=0: keep Z for X after changing B.
Test10:
	clra
	staa ptr
	ldx ptr
	ldab ptr+1
	stab result
	pulb
	bne L10
	clrb
	ldx #0
	stx result
L10:	rts
