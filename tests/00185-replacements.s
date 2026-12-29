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
; Known C and H allow shortening even when CCR is live.
	ldaa #0
	tap
	ldab #0
	ldaa #2
	adda #1
	rts

Test2:
	ldaa #$20
	tap
	ldaa #15
	adda #1
	rts

Test3:
	ldaa #1
	tap
	eora #255
	rts

; Unknown or changed C must be preserved.
Test4:
	ldaa #0
	rts

Test5:
	ldaa #1
	tap
	ldab #0
	rts

; COM changes C, so ADD cannot also become INC.
Test6:
	ldaa #0
	tap
	ldaa #254
	eora #255
	adda #1
	rts

; CLR changes C, so SUB cannot also become DEC.
Test7:
	ldaa #1
	tap
	ldab #0
	subb #1
	rts

; Both successors must overwrite C.
Test8:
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
Test9:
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
Test10:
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
Test11:
	ldaa #127
	staa value
	ldaa #128
	rts

Test12:
	ldab #128
	stab value
	ldab #127
	rts
