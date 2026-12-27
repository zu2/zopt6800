; CMP/SUB: 128 - 1 = 127, V=1, C=0.
	ldaa #128
	cmpa #1
	jmi fail
	jvc fail
	jcs fail
	jeq fail
	tsta
	jpl fail
	suba #1
	jmi fail
	jvc fail
	jeq fail
	rts

; CMPB: 0 - 1 = 255, N=1, C=1.
	ldab #0
	cmpb #1
	jpl fail
	jcc fail
	jvs fail
	jeq fail
	tstb
	jne fail
	subb #1
	jpl fail
	jcc fail
	rts

; CBA/SBA: A=5, B=5.
	ldaa #5
	tab
	cba
	jne fail
	tsta
	jeq fail
	sba
	jne fail
	tstb
	jeq fail
	rts

; BIT/AND: A unchanged by BIT, C unchanged by both.
	ldaa #128
	sec
	bita #1
	jne fail
	jcc fail
	tsta
	jpl fail
	sec
	anda #1
	jne fail
	jcc fail
	tsta
	jne fail
	rts

	ldab #129
	bitb #128
	jpl fail
	jeq fail
	andb #1
	jmi fail
	jeq fail
	rts

; ADDB/ADCA: $7fff + 1 = $8000.
	ldaa #127
	ldab #255
	addb #1
	jne fail
	jcc fail
	adca #0
	jpl fail
	jvc fail
	jcs fail
	rts

; SUBB/SBCA: $8000 - 1 = $7fff.
	ldaa #128
	ldab #0
	subb #1
	jpl fail
	jcc fail
	sbca #0
	jmi fail
	jvc fail
	jcs fail
	rts

; C=0: ADC/SBC.
	clc
	ldab #127
	adcb #1
	jpl fail
	jvc fail
	jcs fail
	sbcb #1
	jmi fail
	jvc fail
	jcs fail
	rts

; C unknown: ADC/SBC/rotate results unknown.
	ldaa #0
	adca #0
	jeq unknown
	rts

	ldab #0
	sbcb #0
	jeq unknown
	rts

	ldaa #0
	rola
	jeq unknown
	rts

; ROL/ROR: C in and out.
	sec
	ldaa #128
	rola
	jmi fail
	jcc fail
	jvc fail
	rora
	jpl fail
	jcc fail
	jvs fail
	rts

; NEG/COM/LSR/ASR/ASL.
	ldab #128
	negb
	jvc fail
	jcc fail
	jpl fail
	comb
	jvs fail
	jcc fail
	lsrb
	jvc fail
	jcc fail
	aslb
	jcs fail
	jeq fail
	rts

	ldaa #129
	asra
	jpl fail
	jcc fail
	jvs fail
	rts

; Memory operand.
	ldab #3
	stab value
	ldaa #4
	adda value
	cmpa #7
	jne fail
	rts

; ABA/OR/EOR.
	ldaa #3
	ldab #5
	aba
	oraa #128
	eora #136
	jne fail
	rts

; CPX: same high byte, unequal low bytes.
	ldx #$0100
	sec
	cpx #$0101
	jmi fail
	jvs fail
	jeq fail
	jcc fail
	rts

; CPX: high-byte signed overflow, no borrow from low byte.
	ldx #$8000
	clc
	cpx #$0101
	jmi fail
	jvc fail
	jeq fail
	jcs fail
	rts

; CPX: negative high-byte result, V=0.
	ldx #$1100
	cpx #$1200
	jpl fail
	jvs fail
	jeq fail
	rts

; CPX: equal word in memory; C unchanged.
	ldx #$1234
	stx ptr
	sec
	cpx ptr
	jne fail
	jmi fail
	jvs fail
	jcc fail
	rts

; Unknown CPX operand.
	ldx #$1234
	cpx #symbol
	jeq unknown
	rts

fail:
	staa error
	rts

unknown:
	stab result
	rts
