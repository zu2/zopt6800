	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
	.export Test9
	.export Test10
	.export Test11
	.export Test12
; Memory-only N/Z: LSR clears C/V when bit 0 was zero.
	ldaa value
	anda #254
	staa value
	lsr value
	tst value
	rts

; Both memory locations belong to one Value after PULA.
Test2:
	ldaa buf
	staa buf+1
	pula
	tst buf
	beq L1
	tst buf+1
	rts
L1:	rts

; INC changes memory, not X.
Test3:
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
Test4:
	ldx ptr
	stx saved
	ldx other
	tsx
	inx
	rts

; Loading SP does not restore flags from old X.
Test5:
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
Test6:
	tst 0,x
	beq L4
	rts
L4:	tsx
	tst 0,x
	jne unknown
	rts

; LDS invalidates indexed stack locations.
Test7:
	tsx
	tst 0,x
	beq L5
	rts
L5:	lds ptr
	tst 0,x
	jne unknown
	rts

; A direct address does not depend on X or SP.
Test8:
	clrb
	stab ptr+1
	tst ptr
	ldx ptr
	tst ptr
	rts

Test9:
	clrb
	stab ptr+1
	tst ptr
	lds ptr
	tst ptr
	rts

; An untracked TST still proves N=0 on the Z=1 edge.
Test10:
	tst $8000
	bne L6
	jmi fail
L6:	tst $8000
	rts

; Memory-only slots are full and may be reused.
Test11:
	inc buf
	inc buf+1
	inc buf+2
	inc buf+3
	inc buf+4
	asl buf+5
	lsr buf+5
	tst buf+5
	rts

Test12:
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
