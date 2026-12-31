	.export add_pair
	.export clobber
	.export rotate
	.export carry_branch
	.export addr_word
	.export separate_bytes
add_pair:
	ldx #symbol
	stx saved
	ldaa #>symbol
	ldab #<symbol
	addb #1
	inx
	adca #0
	staa ptr
	stab ptr+1
	ldx ptr
	ldaa 0,x
	rts
clobber:
	ldaa #>symbol
	ldab #<symbol
	addb #1
	clc
	adca #0
	staa ptr
	stab ptr+1
	ldx ptr
	ldaa 0,x
	rts
rotate:
	ldaa value
	rola
	rora
	cmpa value
	jne fail
	rts
carry_branch:
	ldaa value
	asla
	bcc L1
	ldaa value
	bpl fail
	rts
L1:
	ldaa value
	bmi fail
	rts
addr_word:
	ldx #symbol
	ldaa 1,x
	inx
	cpx #symbol+1
	bne fail
	stx ptr
	rts
separate_bytes:
	ldx #symbol
	stx ptr
	ldab ptr+1
	addb #1
	stab ptr+1
	ldab ptr
	adcb #0
	stab ptr
	ldx ptr
	ldaa 0,x
	rts
fail:
	ldaa #$ff
	rts
