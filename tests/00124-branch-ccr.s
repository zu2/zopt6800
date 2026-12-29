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
; Z on both paths; CMPA equality still records A.
	cmpa #7
	beq L1
	ins
	beq L2
	staa buf
	rts
L1:	ins
	bne L2
	ldaa #7
	staa buf
L2:	rts

; C on both paths; INCA preserves C.
Test2:
	jcs L3
	inca
	bcs L4
	staa buf
	rts
L3:	inca
	bcc L4
	staa buf
L4:	rts

; N on both paths.
Test3:
	bpl L5
	ins
	bpl L6
	staa buf
	rts
L5:	ins
	bmi L6
	staa buf
L6:	rts

; V on both paths.
Test4:
	bvc L7
	ins
	bvc L8
	staa buf
	rts
L7:	ins
	bvs L8
	staa buf
L8:	rts

; BHI taken: C=0, Z=0.
Test5:
	bhi L9
	rts
L9:	ins
	bcs L10
	ins
	beq L10
	staa buf
L10:	rts

; BLS fallthrough: C=0, Z=0.
Test6:
	bls L11
	ins
	bcs L12
	ins
	beq L12
	staa buf
L11:	rts
L12:	stab buf
	rts

; BGT taken with V=0: N=0, Z=0.
Test7:
	clv
	jgt L13
	rts
L13:	ins
	bmi L14
	ins
	beq L14
	staa buf
L14:	rts

; BGT taken with V unknown: Z=0, N and V unknown.
Test8:
	bgt L15
	rts
L15:	ins
	beq L16
	bmi L16
	staa buf
L16:	rts

; Different C on incoming paths.
Test9:
	bcs L17
	ins
L17:	bcs L18
	staa buf
L18:	rts

; A write to CCR kills the incoming fact.
Test10:
	bne L19
	tsta
	bne L20
	staa buf
L19:	rts
L20:	stab buf
	rts

; Unresolved target still gives Z=1 on fallthrough.
Test11:
	jne external
	ins
	bne L21
	staa buf
L21:	rts
