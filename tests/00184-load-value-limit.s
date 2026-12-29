	.export Test2
	.export Test3
	.export Test4
; LDAA: the operand is discarded when allocating A.
	ldaa #18
	staa target
	ldaa source
	tst m1
	tst m2
	tst m3
	ldaa target
	rts

; LDAB: the operand is discarded when allocating B.
Test2:
	ldab #52
	stab target
	ldab source
	tst m1
	tst m2
	tst m3
	ldab target
	rts

; LDAA: only the upper four bits are known.
Test3:
	anda #15
	staa target
	ldaa source
	tst m1
	tst m2
	tst m3
	ldaa target
	anda #240
	rts

; LDAB: only the lower four bits are known.
Test4:
	orab #15
	stab target
	ldab source
	tst m1
	tst m2
	tst m3
	ldab target
	andb #15
	rts
