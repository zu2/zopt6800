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
	ldaa ptr
	ldx ptr
	clc
	tsta
	beq L2
	staa result
L2:	rts

; A=XL, XH=0: Z matches but N need not match.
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
	ldaa ptr+1
	ldx ptr
	clc
	tsta
	bmi L9
	staa result
L9:	rts

; B=XL, XH=0: keep Z for X after changing B.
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
