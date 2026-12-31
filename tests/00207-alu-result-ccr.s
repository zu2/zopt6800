	.export compare
	.export compare_x
	.export compare_high
	.export rotate
	.export carry
	.export bit_test
compare:
	ldaa value
	tab
	incb
	cba
	beq fail
	bpl fail
	rts
compare_x:
	ldx #symbol
	inx
	cpx #symbol
	beq fail
	rts
compare_high:
	sec
	ldx #$0000
	cpx #$0001
	bmi fail
	beq fail
	bcc fail
	rts
rotate:
	ldaa value
	anda #$7f
	sec
	rola
	rora
	bmi fail
	bcc fail
	bvc fail
	rts
carry:
	ldaa #$ff
	adca #0
	bcc L1
	bne fail
	rts
L1:
	beq fail
	rts
bit_test:
	ldaa value
	bita #$80
	beq L2
	tsta
	bpl fail
	rts
L2:
	tsta
	bmi fail
	rts
fail:
	staa error
	rts
