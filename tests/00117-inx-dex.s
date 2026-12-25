	ldx	#255
	inx
	ldx	#256
	stx	ptr
	dex
	ldx	#255
	stx	ptr
	ldx	#65535
	inx
	ldx	#0
	stx	ptr
	dex
	ldx	#65535
	stx	ptr
	ldx	#foo
	inx
	ldx	#foo+1
	ldab	2,x
	ldab	foo+3
	dex
	ldx	#foo
	stx	ptr
	rts
