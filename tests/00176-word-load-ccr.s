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
	.export Test13
	.export Test14
	.export Test15
	.export Test16
	.export Test17
; Immediate LDX/LDS: N, Z, V and C.
	sec
	sev
	ldx #$8000
	jpl fail
	jeq fail
	jvs fail
	jcc fail
	rts

Test2:
	clc
	sev
	lds #0
	jmi fail
	jne fail
	jvs fail
	jcs fail
	rts

Test3:
	lds #$8000
	jpl fail
	jeq fail
	rts

; Known bytes.
Test4:
	clra
	staa ptr
	staa ptr+1
	ldx ptr
	jne fail
	jmi fail
	lds ptr
	jne fail
	jmi fail
	rts

; XH bit 7 = 1.
Test5:
	oraa #$80
	staa ptr
	ldx ptr
	jpl fail
	jeq fail
	lds ptr
	jpl fail
	jeq fail
	rts

; XH = 0, XL unknown.
Test6:
	clra
	staa ptr
	ldx ptr
	jmi fail
	jeq unknown
	lds ptr
	jmi fail
	jeq unknown
	rts

; XL bit 0 = 1, XH unknown.
Test7:
	orab #1
	stab ptr+1
	ldx ptr
	jeq fail
	jmi unknown
	lds ptr
	jeq fail
	jmi unknown
	rts

; LDX 0,X: X = $8000, not [new X].
Test8:
	ldaa #$80
	staa 0,x
	clrb
	stab 1,x
	ldx 0,x
	jpl fail
	jeq fail
	cpx #$8000
	jne fail
	ldaa 0,x
	jpl unknown
	ldx 0,x
	jne unknown
	rts

; Indexed zero loads.
Test9:
	clra
	staa 0,x
	staa 1,x
	ldx 0,x
	jne fail
	jmi fail
	rts

Test10:
	clra
	staa 0,x
	staa 1,x
	lds 0,x
	jne fail
	jmi fail
	rts

; Indexed LDX with partial bits.
Test11:
	oraa #$80
	staa 2,x
	ldx 2,x
	jpl fail
	jeq fail
	cpx #0
	jpl fail
	rts

; Indexed LDS with partial bits.
Test12:
	orab #1
	stab 1,x
	lds 0,x
	jeq fail
	jmi unknown
	rts

; LDS through old X; discard SP-relative expressions.
Test13:
	tsx
	ldaa #$80
	staa 0,x
	clrb
	stab 1,x
	lds 0,x
	jpl fail
	jeq fail
	tsx
	stx result
	rts

; X == SP after LDS ptr.
Test14:
	ldx ptr
	lds ptr
	inx
	tsx
	stx result
	rts

; CPX: N/V from high-byte subtraction, Z from both bytes.
Test15:
	sec
	ldx #$8000
	cpx #$7fff
	jmi fail
	jvc fail
	jeq fail
	jcc fail
	rts

Test16:
	ldx #$1200
	cpx #$1201
	jmi fail
	jvs fail
	jeq fail
	rts

Test17:
	ldx #$1234
	cpx #$1234
	jmi fail
	jvs fail
	jne fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
