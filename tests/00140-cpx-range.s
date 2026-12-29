	.export Test2
	.export Test3
	.export Test4
	.export Test5
; XH=0..127, XH-128 overflows, C preserved.
	anda #127
	staa ptr
	ldx ptr
	clc
	cpx #32768
	jpl fail
	jvc fail
	jcs fail
	jeq fail
	rts

; XH=16..31, XH-32 is negative without overflow.
Test2:
	anda #15
	adda #16
	staa ptr
	ldx ptr
	sec
	cpx #8192
	jpl fail
	jvs fail
	jcc fail
	jeq fail
	rts

; Low byte known nonzero from ADD, high byte unknown.
Test3:
	andb #15
	addb #16
	stab ptr+1
	ldx ptr
	cpx #0
	jeq fail
	jmi unknown
	rts

; Equal high byte, low byte may equal operand.
Test4:
	clra
	staa ptr
	andb #15
	addb #16
	stab ptr+1
	ldx ptr
	cpx #16
	jmi fail
	jvs fail
	jeq unknown
	rts

; Memory operand: high bytes partially known.
Test5:
	anda #15
	staa ptr
	orab #240
	stab ptr+2
	ldx ptr
	cpx ptr+2
	jmi fail
	jvs fail
	jeq fail
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
