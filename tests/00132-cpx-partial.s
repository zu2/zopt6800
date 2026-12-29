	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
; XH=128, XL unknown: high-byte subtraction overflows.
	ldaa #128
	staa ptr
	ldx ptr
	sec
	cpx #256
	jmi fail
	jvc fail
	jcc fail
	jeq fail
	rts

; XH=128, XL unknown: equal high bytes.
Test2:
	ldaa #128
	staa ptr
	ldx ptr
	cpx #32768
	jmi fail
	jvs fail
	jeq unknown
	rts

; XH unknown, XL=1: unequal low bytes.
Test3:
	ldab #1
	stab ptr+1
	ldx ptr
	cpx #32768
	jeq fail
	jmi unknown
	jvs unknown
	rts

; XH unknown, XL=1: equal low bytes.
Test4:
	ldab #1
	stab ptr+1
	ldx ptr
	cpx #32769
	jeq unknown
	jmi unknown
	jvs unknown
	rts

; Memory operand: only high byte matches.
Test5:
	ldx ptr
	stab ptr+1
	cpx ptr
	jmi fail
	jvs fail
	jeq unknown
	rts

; Memory operand: only low byte differs.
Test6:
	ldab #1
	stab ptr+1
	ldx ptr
	ldab #2
	stab ptr+1
	cpx ptr
	jeq fail
	jmi fail
	jvs fail
	rts

; LDX/STX: high known, low unknown.
Test7:
	ldaa #128
	staa ptr
	ldx ptr
	jpl fail
	jeq fail
	stx result
	jpl fail
	jeq fail
	rts

; LDX/STX: low nonzero, high unknown.
Test8:
	ldab #1
	stab ptr+1
	ldx ptr
	jeq fail
	jmi unknown
	stx result
	jeq fail
	rts

fail:
	staa error
	rts
unknown:
	stab result
	rts
