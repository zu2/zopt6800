; N == V survives INS.
	bge L1
	rts
L1:	ins
	jlt fail
	rts

; C || Z, !C -> Z.
	bls L2
	rts
L2:	ins
	bcs L3
	ins
	jne fail
L3:	rts

; N != V, N -> !V.
	blt L4
	rts
L4:	ins
	bpl L5
	ins
	jvs fail
L5:	rts

; (N != V) || Z, !Z -> N != V.
	ble L6
	rts
L6:	ins
	beq L7
	ins
	jge fail
L7:	rts

; N == V, (N != V) || Z -> Z -> C || Z.
	bge L8
	rts
L8:	ins
	bgt L9
	ins
	jhi fail
L9:	rts

; BGT -> BGE and BNE.
	jgt L10
	rts
L10:	ins
	jlt fail
	rts

fail:	staa error
	rts
