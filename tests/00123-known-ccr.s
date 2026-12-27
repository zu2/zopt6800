	ldaa #128
	bpl L1
	staa buf
L1:	rts

	sec
	ldab #0
	bne L2
	bcc L2
	stab buf
L2:	rts

	ldaa #1
	tap
	tsta
	beq L3
	stab buf
L3:	rts

	ldaa #128
	tap
	tab
	bpl L4
	stab buf
L4:	rts

	ldab #0
	tap
	tba
	bne L5
	staa buf
L5:	rts

	ldaa #0
	tap
	staa buf
	bne L6
	stab buf
L6:	rts

	ldx #$8000
	bpl L7
	stx buf
L7:	rts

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

	ldx #0
	dex
	bmi L9
	beq L9
	stx buf
L9:	rts

	ldx #$100
	tsta
	cpx #0
	beq L10
	stx buf
L10:	rts

	ldaa #127
	inca
	bvc L11
	bpl L11
	staa buf
L11:	rts

	ldab #128
	decb
	bvc L12
	bmi L12
	stab buf
L12:	rts

	ldaa #255
	inca
	bvs L13
	bne L13
	staa buf
L13:	rts

	ldab #1
	decb
	bvs L14
	bne L14
	stab buf
L14:	rts

	bcs L15
	ldaa #1
	bra L16
L15:	ldaa #2
L16:	beq L17
	staa buf
L17:	rts

	bcs L18
	ldaa #0
	bra L19
L18:	ldaa #1
L19:	beq L20
	staa buf
L20:	rts

	ldab #1
	cmpb #2
	beq L21
	stab buf
L21:	rts

	ldaa #1
	bita #2
	beq L22
	staa buf
L22:	rts

	ldx #symbol
	beq L23
	stx buf
L23:	rts

	ldaa #128
	bmi L24
	stab buf
L24:	rts

	ldx #$8000
	tsta
	stx buf
	bpl L25
	stab buf
L25:	rts

	ldx #1
	cpx #1
	bne L26
	stx buf
L26:	rts

	ldaa #127
	ldab #255
	addb #1
	adca #0
	bpl L27
	staa buf
L27:	rts

	ldaa #1
	ldab #0
	subb #1
	sbca #0
	bne L28
	stab buf
L28:	rts
