; Known C and H allow shortening even when CCR is live.
	ldaa #0
	tap
	ldab #0
	ldaa #2
	adda #1
	rts

	ldaa #$20
	tap
	ldaa #15
	adda #1
	rts

	ldaa #1
	tap
	eora #255
	rts

; Unknown or changed C must be preserved.
	ldaa #0
	rts

	ldaa #1
	tap
	ldab #0
	rts

; COM changes C, so ADD cannot also become INC.
	ldaa #0
	tap
	ldaa #254
	eora #255
	adda #1
	rts

; CLR changes C, so SUB cannot also become DEC.
	ldaa #1
	tap
	ldab #0
	subb #1
	rts

; Both successors must overwrite C.
	ldaa #0
	tap
	ldaa #254
	eora #255
	inx
	beq L1
	adda #1
	rts
L1:	adda #1
	rts

; C is dirty on the back edge.
	ldaa #0
	tap
L2:	ldaa #1
	adda #1
	inx
	beq L3
	eora #255
	staa value
	bra L2
L3:	rts

; Common writes kill dirt.
	ldaa #0
	tap
	ldaa #254
	eora #255
	staa value
	ldaa #0
	tap
	ldaa #2
	adda #1
	rts

; INC/DEC would set V, unlike loads.
	ldaa #127
	staa value
	ldaa #128
	rts

	ldab #128
	stab value
	ldab #127
	rts
