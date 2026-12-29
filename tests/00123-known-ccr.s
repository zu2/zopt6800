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
	.export Test12
	.export Test13
	.export Test14
	.export Test15
	.export Test16
	.export Test17
	.export Test18
	.export Test19
	.export Test20
	.export Test21
	.export Test22
	.export Test23
	.export Test24
	ldaa #128
	bpl L1
	staa buf
L1:	rts

Test2:
	sec
	ldab #0
	bne L2
	bcc L2
	stab buf
L2:	rts

Test3:
	ldaa #1
	tap
	tsta
	beq L3
	stab buf
L3:	rts

Test4:
	ldaa #128
	tap
	tab
	bpl L4
	stab buf
L4:	rts

Test5:
	ldab #0
	tap
	tba
	bne L5
	staa buf
L5:	rts

Test6:
	ldaa #0
	tap
	staa buf
	bne L6
	stab buf
L6:	rts

Test7:
	ldx #$8000
	bpl L7
	stx buf
L7:	rts

Test8:
	ldx #$ffff
	sec
	sev
	inx
	bpl L8
	bne L8
	bcc L8
	bvc L8
	stx buf
L8:	rts

Test9:
	ldx #0
	dex
	bmi L9
	beq L9
	stx buf
L9:	rts

Test10:
	ldx #$100
	tsta
	cpx #0
	beq L10
	stx buf
L10:	rts

Test11:
	ldaa #127
	inca
	bvc L11
	bpl L11
	staa buf
L11:	rts

Test12:
	ldab #128
	decb
	bvc L12
	bmi L12
	stab buf
L12:	rts

Test13:
	ldaa #255
	inca
	bvs L13
	bne L13
	staa buf
L13:	rts

Test14:
	ldab #1
	decb
	bvs L14
	bne L14
	stab buf
L14:	rts

Test15:
	bcs L15
	ldaa #1
	bra L16
L15:	ldaa #2
L16:	beq L17
	staa buf
L17:	rts

Test16:
	bcs L18
	ldaa #0
	bra L19
L18:	ldaa #1
L19:	beq L20
	staa buf
L20:	rts

Test17:
	ldab #1
	cmpb #2
	beq L21
	stab buf
L21:	rts

Test18:
	ldaa #1
	bita #2
	beq L22
	staa buf
L22:	rts

Test19:
	ldx #symbol
	beq L23
	stx buf
L23:	rts

Test20:
	ldaa #128
	bmi L24
	stab buf
L24:	rts

Test21:
	ldx #$8000
	tsta
	stx buf
	bpl L25
	stab buf
L25:	rts

Test22:
	ldx #1
	cpx #1
	bne L26
	stx buf
L26:	rts

Test23:
	ldaa #127
	ldab #255
	addb #1
	adca #0
	bpl L27
	staa buf
L27:	rts

Test24:
	ldaa #1
	ldab #0
	subb #1
	sbca #0
	bne L28
	stab buf
L28:	rts
