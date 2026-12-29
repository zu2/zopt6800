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
	.export Test18
	.export Test19
	.export Test20
	.export Test21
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
Test2:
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
Test3:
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
Test4:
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

Test5:
	ldab #129
	bitb #128
	jpl fail
	jeq fail
	andb #1
	jmi fail
	jeq fail
	rts

; ADDB/ADCA: $7fff + 1 = $8000.
Test6:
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
Test7:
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
Test8:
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
Test9:
	ldaa #0
	adca #0
	jeq unknown
	rts

Test10:
	ldab #0
	sbcb #0
	jeq unknown
	rts

Test11:
	ldaa #0
	rola
	jeq unknown
	rts

; ROL/ROR: C in and out.
Test12:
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
Test13:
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

Test14:
	ldaa #129
	asra
	jpl fail
	jcc fail
	jvs fail
	rts

; Memory operand.
Test15:
	ldab #3
	stab value
	ldaa #4
	adda value
	cmpa #7
	jne fail
	rts

; ABA/OR/EOR.
Test16:
	ldaa #3
	ldab #5
	aba
	oraa #128
	eora #136
	jne fail
	rts

; CPX: same high byte, unequal low bytes.
Test17:
	ldx #$0100
	sec
	cpx #$0101
	jmi fail
	jvs fail
	jeq fail
	jcc fail
	rts

; CPX: high-byte signed overflow, no borrow from low byte.
Test18:
	ldx #$8000
	clc
	cpx #$0101
	jmi fail
	jvc fail
	jeq fail
	jcs fail
	rts

; CPX: negative high-byte result, V=0.
Test19:
	ldx #$1100
	cpx #$1200
	jpl fail
	jvs fail
	jeq fail
	rts

; CPX: equal word in memory; C unchanged.
Test20:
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
Test21:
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
