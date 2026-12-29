	.export Test2
	.export Test3
	.export Test4
; No register holds the incremented or complemented byte.
	clr buf
	inc buf
	inc buf
	com buf
	tst buf
	jpl fail
	ldab buf
	cmpb #253
	jne fail
	rts

; Partially known memory results (Z becomes unknown at TST).
Test2:
	anda #15
	staa buf
	pula
	inc buf
	tst buf
	jeq unknown
	jmi fail
	asl buf
	ldab buf
	bitb #193
	jne fail
	rts

; Unknown input carry, known result sign and low bits.
Test3:
	ldaa #128
	staa buf
	pula
	rol buf
	tst buf
	jmi fail
	ldab buf
	bitb #254
	jne fail
	rts

; CPX reads both memory-only bytes.
Test4:
	clr buf
	inc buf
	clr buf+1
	ldx #256
	cpx buf
	jne fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
