	ldx	#255
	inx
	ldx	#256
	stx	ptr
	dex
	ldx	#255
	stx	ptr+2
	ldx	#65535
	inx
	ldx	#0
	stx	ptr+4
	dex
	ldx	#65535
	stx	ptr+6
	ldx	#foo
	inx
	ldx	#foo+1
	ldab	2,x
	ldab	foo+3
	dex
	ldx	#foo
	stx	ptr+8
	rts
