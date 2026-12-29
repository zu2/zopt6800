	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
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

Test2:
	ldab #127
	stab a
	ldab #128
	bvs L1
	ldaa #128
	staa b
	ldaa #127
L1:
	rts

Test3:
	clrb
	stab a
	ldab #255
	stab b
	ldab #0
	adca #0
	rts

Test4:
	ldaa #5
	staa a
	jsr func
	ldaa #6
	beq L2
	inca
L2:	ldab #6
	rts

Test5:
	ldaa #2
	staa a
;@opt off
	ldaa #3
;@opt on
	ldab #2
	rts

Test6:
	ldaa #10
	staa a
	ldab a
	stab c
	ldab #11
	rts

Test7:
	ldab #20
	stab b
	ldaa b
	staa d
	ldaa #19
	rts

Test8:
	ldaa #0
	adda #1
	ldab #1
	aba
