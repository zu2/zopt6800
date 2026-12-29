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
; LDS reload: X=SP+1 unchanged.
	lds ptr
	tsx
	lds ptr
	tsx
	rts

Test2:
	lds #$1234
	tsx
	lds #$1234
	tsx
	rts

Test3:
	lds #frame
	tsx
	lds #frame
	tsx
	rts

; Different SP invalidates X=SP+1.
Test4:
	lds ptr
	tsx
	stx saved
	lds other
	tsx
	rts

; Indexed LDS reload preserves stack locations.
Test5:
	lds #$1234
	tsx
	sts 2,x
	ldaa #$55
	staa 4,x
	lds 2,x
	tsx
	ldaa 4,x
	cmpa #$55
	jne fail
	rts

; Indexed LDX reload preserves X=SP+1.
Test6:
	lds ptr
	tsx
	stx 2,x
	ldx 2,x
	tsx
	rts

; LDX reads old X, not new X.
Test7:
	ldaa #$80
	staa 0,x
	clrb
	stab 1,x
	ldx 0,x
	cpx #$8000
	jne fail
	ldaa 0,x
	jpl unknown
	rts

; Indexed LDS changes SP, not X.
Test8:
	lds ptr
	tsx
	ldaa #$80
	staa 0,x
	clrb
	stab 1,x
	lds 0,x
	jpl fail
	tsx
	cpx #$8001
	jne fail
	rts

; LDS restores N/Z/V, not H/I/C.
Test9:
	lds #$8000
	tsx
	ldaa #$0f
	adda #1
	sei
	sec
	sev
	lds #$8000
	tsx
	jpl fail
	jeq fail
	jvs fail
	jcc fail
	tpa
	cmpa #$f9
	jne fail
	rts

; Unknown N/Z must be restored.
Test10:
	lds ptr
	clra
	lds ptr
	jeq unknown
	rts

; Numeric absolute addresses are not tracked.
Test11:
	lds $8000
	lds $8000
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
