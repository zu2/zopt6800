	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; N == V survives INS.
	bge L1
	rts
L1:	ins
	jlt fail
	rts

; C || Z, !C -> Z.
Test2:
	bls L2
	rts
L2:	ins
	bcs L3
	ins
	jne fail
L3:	rts

; N != V, N -> !V.
Test3:
	blt L4
	rts
L4:	ins
	bpl L5
	ins
	jvs fail
L5:	rts

; (N != V) || Z, !Z -> N != V.
Test4:
	ble L6
	rts
L6:	ins
	beq L7
	ins
	jge fail
L7:	rts

; N == V, (N != V) || Z -> Z -> C || Z.
Test5:
	bge L8
	rts
L8:	ins
	bgt L9
	ins
	jhi fail
L9:	rts

; BGT -> BGE and BNE.
Test6:
	jgt L10
	rts
L10:	ins
	jlt fail
	rts

fail:	staa error
	rts
