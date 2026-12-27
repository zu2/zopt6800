; TAP: N=Z=1, V=C=0.
	ldaa #$cc
	tap
	jpl fail
	jne fail
	jvs fail
	jcs fail
	cmpa #$cc
	jne fail
	rts

; TAP: all six CCR bits.
	ldaa #$3f
	tap
	tpa
	cmpa #$ff
	jne fail
	rts

	ldaa #$c0
	tap
	tpa
	cmpa #$c0
	jne fail
	rts

; H/I: bit 5/4.
	ldaa #$0f
	adda #1
	cli
	tpa
	cmpa #$e0
	jne fail
	rts

	ldaa #0
	adda #0
	sei
	tpa
	cmpa #$d4
	jne fail
	rts

; TAP with known bits.
	anda #$fc
	oraa #$08
	tap
	jpl fail
	jcs fail
	jvs fail
	jeq unknown
	rts

; TPA with known bits.
	clc
	sev
	cli
	tpa
	bita #$11
	jne fail
	bita #$02
	jeq fail
	bita #$20
	jeq unknown
	rts

; TPA always sets bits 7 and 6.
	tpa
	bita #$80
	jeq fail
	bita #$40
	jeq fail
	rts

; TPA does not change CCR.
	ldaa #$35
	tap
	tpa
	jmi fail
	jne fail
	jvs fail
	jcc fail
	tsta
	jpl fail
	jeq fail
	tpa
	cmpa #$f8
	jne fail
	rts

	ldaa #$0a
	tap
	tpa
	jpl fail
	jeq fail
	jvc fail
	jcs fail
	rts

; TAP replaces old N/Z relations.
	clrb
	ldaa #$08
	tap
	jpl fail
	jeq fail
	tstb
	jne fail
	rts

	ldaa #$08
	ldab value
	tap
	tstb
	jpl unknown
	rts

; TPA must not attach N/Z to A.
	ldab value
	tpa
	bmi L1
	rts
L1:	tstb
	jpl fail
	rts

; Unknown CCR bits remain unknown.
	ldaa value
	tap
	jcs unknown
	tpa
	bita #$20
	jne unknown
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
