	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; INX changes Z, not N/V.
	bge L1
	rts
L1:	inx
	jlt fail
	rts

; CLV changes V.
Test2:
	bge L2
	rts
L2:	clv
	jlt unknown
	rts

; CLC changes C, not Z.
Test3:
	bls L3
	rts
L3:	clc
	jls unknown
	rts

; SEC does not change N/V/Z.
Test4:
	bgt L4
	rts
L4:	sec
	jle fail
	rts

; INX changes Z but BHI already implied C=0.
Test5:
	bhi L5
	rts
L5:	inx
	jcs fail
	jne unknown
	rts

; BHI after INX implies CMPA's C=0, not CMPA's Z=0.
Test6:
	cmpa #192
	inx
	bhi L6
	rts
L6:	bita #128
	jeq fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
