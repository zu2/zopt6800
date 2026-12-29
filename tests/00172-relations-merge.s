	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; C=1 or Z=1 on incoming paths.
	bcs L1
	bne other
	bra L2
L1:	ins
L2:	ins
	jhi fail
	rts

; N=V on both paths, neither flag is known at L5.
Test2:
	bmi L3
	bvs other
	bra L5
L3:	bvc other
L5:	ins
	jlt fail
	rts

; Different relations at L7.
Test3:
	bge L7
	ins
L7:	ins
	jlt other
	rts

; Back edge invalidates V.
Test4:
	bge L8
	rts
L8:	ins
	jlt other
	clv
	bra L8

; C=1 still implies BLS after a call that changes Z.
Test5:
	bcs L9
	bne other
	bra L10
L9:	jsr carry
L10:	ins
	jhi fail
	rts

; A call preserving N/V preserves BGE.
Test6:
	bge L11
	rts
L11:	jsr nv
	jlt fail
	rts

fail:	staa error
	rts
other:	stab result
	rts
