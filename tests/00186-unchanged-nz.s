; Memory-only N/Z: LSR clears C/V when bit 0 was zero.
	ldaa value
	anda #254
	staa value
	lsr value
	tst value
	rts

; Both memory locations belong to one Value after PULA.
	ldaa buf
	staa buf+1
	pula
	tst buf
	beq L1
	tst buf+1
	rts
L1:	rts

; INC changes memory, not X.
	ldx ptr
	tsta
	cpx #0
	inc ptr
	bmi L2
	cpx #0
	jmi unknown
	rts
L2:	cpx #0
	jpl unknown
	rts

; A new X changes N, even if X is overwritten again.
	ldx ptr
	stx saved
	ldx other
	tsx
	inx
	rts

; Loading SP does not restore flags from old X.
	ldx ptr
	lds ptr
	cpx #0
	lds other
	bmi L3
	cpx #0
	jmi unknown
	rts
L3:	cpx #0
	jpl unknown
	rts

; A new X changes indexed addresses.
	tst 0,x
	beq L4
	rts
L4:	tsx
	tst 0,x
	jne unknown
	rts

; LDS invalidates indexed stack locations.
	tsx
	tst 0,x
	beq L5
	rts
L5:	lds ptr
	tst 0,x
	jne unknown
	rts

; A direct address does not depend on X or SP.
	clrb
	stab ptr+1
	tst ptr
	ldx ptr
	tst ptr
	rts

	clrb
	stab ptr+1
	tst ptr
	lds ptr
	tst ptr
	rts

; An untracked TST still proves N=0 on the Z=1 edge.
	tst $8000
	bne L6
	jmi fail
L6:	tst $8000
	rts

; Memory-only slots are full and may be reused.
	inc buf
	inc buf+1
	inc buf+2
	inc buf+3
	inc buf+4
	asl buf+5
	lsr buf+5
	tst buf+5
	rts

	inc buf
	inc buf+1
	inc buf+2
	inc buf+3
	inc buf+4
	asl buf+5
	lsr buf+5
	tst buf
	rts

unknown:	staa result
	rts
fail:	staa error
	rts
