	ldaa #2
	staa a
	ldaa #3
	staa b
	ldaa #4
	staa f
	ldab #4
	stab c
	ldab #3
	stab d
	ldaa #3
	staa e
	ldaa #2
	rts

	ldab #127
	stab a
	ldab #128
	bvs L1
	ldaa #128
	staa b
	ldaa #127
L1:
	rts

	clrb
	stab a
	ldab #255
	stab b
	ldab #0
	adca #0
	rts

	ldaa #5
	staa a
	jsr func
	ldaa #6
	beq L2
	inca
L2:	ldab #6
	rts

	ldaa #2
	staa a
;@opt off
	ldaa #3
;@opt on
	ldab #2
	rts

	ldaa #10
	staa a
	ldab a
	stab c
	ldab #11
	rts

	ldab #20
	stab b
	ldaa b
	staa d
	ldaa #19
	rts

	ldaa #0
	adda #1
	ldab #1
	aba
