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

; X = buf-2.
	ldx #buf-2
	ldaa 2,x
	ldx 4,x
	rts

; Numeric I/O.
Test2:
	ldx #$8000
	ldab 0,x
	stab 1,x
	rts

; CPX == buf.
Test3:
	cpx #buf
	bne L3
	ldab 1,x
L3:
	rts

; INX / DEX.
Test4:
	inx
	ldab 0,x
	ldx 0,x
	rts
Test5:
	dex
	ldab 1,x
	ldx 2,x
	rts

; Live Z and X.
Test6:
	inx
	beq L6
	ldab 0,x
L6:
	ldx #buf
	rts
Test7:
	inx
	stx saved
	ldx 0,x
	rts

; 0 <= displacement <= 255.
Test8:
	dex
	ldab 0,x
	ldx 0,x
	rts
Test9:
	inx
	ldab 255,x
	ldx 0,x
	rts

; LDX reads old X.
Test10:
	ldx #buf+4
	ldx 1,x
	ldab 0,x
	rts

; X = saved + 2.
Test11:
	ldx saved
	inx
	inx
	stab 0,x
	ldx 1,x
	rts
