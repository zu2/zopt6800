	.export Test2
	.export Test3
	.export Test4
	.export Test5
	ldx	#0
	stx	@long+2
	ldab	@long+3
	pshb
	ldab	@long+2
	pshb
	addb	#2
	rts

Test2:
	ldx	#0
	stx	word
	ldab	word
	adca	#1
	rts

Test3:
	ldx	#$01ff
	stx	word
	addb	word
	suba	word
	eorb	word+1
	addb	#2
	rts

Test4:
	ldx	#$01ff
	stx	word
	addb	word
	daa
	eorb	word+1
	adca	#0
	rts

Test5:
	ldaa	#<foo
	ldab	#<foo
	rts
