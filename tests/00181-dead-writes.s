; Overwritten register and CCR results.
	ldaa #5
	inca
	ldaa #9
	rts

	ldx #1
	ldx #2
	rts

	ldaa #1
	ldab #2
	ldx #3
	ldaa #4
	ldab #5
	ldx #6
	rts

; A is dead but C and H are live.
	adda #1
	ldaa #5
	rts

	adda #1
	clra
	rts

; X is dead but Z is live.
	inx
	tsx
	rts

; Both clears change a register, but one must set CCR.
	clra
	clrb
	pula
	pulb
	tpa
	rts

	clrb
	clra
	pula
	pulb
	tpa
	rts

; Both NEG instructions change registers and produce equal CCR.
	ldaa #1
	ldab #1
	nega
	negb
	pula
	pulb
	tpa
	rts

; Keep the load outside the loop.
	ldx #1
L1:	ldx #1
	decb
	bne L1
	rts

; X reload and both paths.
	beq L2
	ldx #1
	bra L3
L2:	ldx #2
L3:	ldx #3
	rts

; Changed SP must remain, unchanged SP may be removed.
	lds #$1000
	lds #$1000
	lds #$2000
	ins
	des
	pula
	ldaa #5
	lds #$3000
	rts

	ldx #$4001
	txs
	txs
	rts

; Preserve absolute memory reads, but allow tracked reads.
	ldaa $8000
	ldaa #1
	rts

	ldx $8000
	ldx #1
	rts

	ldaa $20
	ldaa #1
	rts

	ldaa value
	ldaa #1
	rts

	ldaa 0,x
	ldaa #1
	rts

; Keep writes regardless of liveness.
	staa value
	ldaa #1
	rts

	sei
	sei
	cli
	cli
	rts

; Keep the stack transfer pattern until converted.
	ldab #5
	pshb
	ldab #6
	pula
	ldab #7
	rts

	ldaa value
	psha
	ldaa other
	pulb
	ldaa #1
	rts
