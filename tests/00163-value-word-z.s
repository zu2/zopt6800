; Z tests both bytes of X, not just its high byte.
	ldx ptr
	bne L1
	ldaa ptr
	jne fail
	ldab ptr+1
	jne fail
L1:	rts

; N tests the high byte alone.
	ldx ptr
	bpl L2
	ldaa ptr
	jpl fail
	ldab ptr+1
	jpl unknown
L2:	rts

; The low byte is known zero.
	clrb
	stab ptr+1
	ldx ptr
	tst ptr
	bne L3
	ldx #0
	stx result
L3:	rts

; The high byte is known zero.
	clra
	staa ptr
	ldx ptr
	tst ptr+1
	bne L4
	ldx #0
	stx result
L4:	rts

; XH and XL hold the same unknown byte.
	staa ptr
	staa ptr+1
	ldx ptr
	bne L5
	ldaa ptr
	jne fail
	staa result
L5:	rts

; With XH=0, the Z relation survives replacement of X.
	clrb
	stab ptr
	ldx ptr
	tsx
	bne L6
	ldaa ptr+1
	jne fail
L6:	rts

; A TST of one byte must not establish the word Z relation.
	ldx ptr
	tst ptr
	bne L7
	ldx #0
	stx result
L7:	rts

fail:	staa error
	rts
unknown:	stab result
	rts
