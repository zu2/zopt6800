; INX changes Z, not N/V.
	bge L1
	rts
L1:	inx
	jlt fail
	rts

; CLV changes V.
	bge L2
	rts
L2:	clv
	jlt unknown
	rts

; CLC changes C, not Z.
	bls L3
	rts
L3:	clc
	jls unknown
	rts

; SEC does not change N/V/Z.
	bgt L4
	rts
L4:	sec
	jle fail
	rts

; INX changes Z but BHI already implied C=0.
	bhi L5
	rts
L5:	inx
	jcs fail
	jne unknown
	rts

; BHI after INX implies CMPA's C=0, not CMPA's Z=0.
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
