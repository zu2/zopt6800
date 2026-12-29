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
; Overwritten register and CCR results.
	ldaa #5
	inca
	ldaa #9
	rts

Test2:
	ldx #1
	ldx #2
	rts

Test3:
	ldaa #1
	ldab #2
	ldx #3
	ldaa #4
	ldab #5
	ldx #6
	rts

; A is dead but C and H are live.
Test4:
	adda #1
	ldaa #5
	rts

Test5:
	adda #1
	clra
	rts

; X is dead but Z is live.
Test6:
	inx
	tsx
	rts

; Both clears change a register, but one must set CCR.
Test7:
	clra
	clrb
	pula
	pulb
	tpa
	rts

Test8:
	clrb
	clra
	pula
	pulb
	tpa
	rts

; Both NEG instructions change registers and produce equal CCR.
Test9:
	ldaa #1
	ldab #1
	nega
	negb
	pula
	pulb
	tpa
	rts

; Keep the load outside the loop.
Test10:
	ldx #1
L1:	ldx #1
	decb
	bne L1
	rts

; X reload and both paths.
Test11:
	beq L2
	ldx #1
	bra L3
L2:	ldx #2
L3:	ldx #3
	rts

; Changed SP must remain, unchanged SP may be removed.
Test12:
	lds #$1000
	lds #$1000
	lds #$2000
	ins
	des
	pula
	ldaa #5
	lds #$3000
	rts

Test13:
	ldx #$4001
	txs
	txs
	rts

; Preserve absolute memory reads, but allow tracked reads.
Test14:
	ldaa $8000
	ldaa #1
	rts

Test15:
	ldx $8000
	ldx #1
	rts

Test16:
	ldaa $20
	ldaa #1
	rts

Test17:
	ldaa value
	ldaa #1
	rts

Test18:
	ldaa 0,x
	ldaa #1
	rts

; Keep writes regardless of liveness.
Test19:
	staa value
	ldaa #1
	rts

Test20:
	sei
	sei
	cli
	cli
	rts

; Keep the stack transfer pattern until converted.
Test21:
	ldab #5
	pshb
	ldab #6
	pula
	ldab #7
	rts

Test22:
	ldaa value
	psha
	ldaa other
	pulb
	ldaa #1
	rts
