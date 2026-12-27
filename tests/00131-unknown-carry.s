; ADC: 1+2+C = 3 or 4.
	ldaa #1
	adca #2
	jmi fail
	jeq fail
	jvs fail
	jcs fail
	ldaa #3
	staa result
	rts

; ADC: 127+0+C = 127 or 128.
	ldab #127
	adcb #0
	jcs fail
	jeq fail
	jmi unknown
	jvs unknown
	rts

; SBC: 5-2-C = 3 or 2.
	ldab #5
	sbcb #2
	jmi fail
	jeq fail
	jvs fail
	jcs fail
	ldab #3
	stab result
	rts

; SBC: A-A-C = 0 or 255.
	ldaa value
	sbca value
	jvs fail
	jcs unknown
	jeq unknown
	rts

; ROR: 3 -> 1 or 129, C=1.
	ldaa #3
	rora
	jcc fail
	jeq fail
	jmi unknown
	jvs unknown
	rts

; ROL: 128 -> 0 or 1, C=V=1, N=0.
	ldab #128
	rolb
	jcc fail
	jvc fail
	jmi fail
	jeq unknown
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
