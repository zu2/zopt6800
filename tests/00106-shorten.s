	ldx	#0
	stx	@long+2
	ldab	@long+3
	pshb
	ldab	@long+2
	pshb
	addb	#2
	rts

	ldx	#0
	stx	word
	ldab	word
	adca	#1
	rts

	ldx	#$01ff
	stx	word
	addb	word
	suba	word
	eorb	word+1
	addb	#2
	rts

	ldx	#$01ff
	stx	word
	addb	word
	daa
	eorb	word+1
	adca	#0
	rts

	ldaa	#<foo
	ldab	#<foo
	rts
