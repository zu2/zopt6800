; Overwritten compares and tests.
	cmpa #42
	cmpa #43
	rts

	cba
	clra
	rts

	cpx #$1234
	ldaa #1
	rts

; LDAA does not overwrite C.
	cmpa #42
	ldaa #1
	rts

	bita #$80
	ldaa #1
	rts

; One SEC must remain.
	sec
	sec
	adca #0
	rts

	sec
	clc
	rts

	sev
	sev
	rts

	clv
	clv
	rts

; Both edges supply C.
	beq L1
	sec
	sec
	bra L2
L1:	clc
	clc
L2:	adca #0
	rts

; The back edge also needs C.
	ldab count
L3:	sec
	sec
	adca #0
	decb
	bne L3
	rts

; Calls preserving, reading and changing C.
	sec
	jsr keep_c
	sec
	adca #0
	rts

	sec
	sec
	jsr read_c
	sec
	adca #0
	rts

	sec
	jsr clobber
	sec
	adca #0
	rts

; An unknown call may read C.
	sec
	sec
	jsr unknown
	rts

; Tracked memory reads.
	cmpa value
	clra
	rts

	tst 0,x
	clra
	rts

	bitb value
	ldab #1
	rts

; Numeric absolute reads and memory writes remain.
	cmpa $8000
	clra
	rts

	tst $8000
	clra
	rts

	staa value
	clra
	rts

	inc value
	clra
	rts

; I writes remain even when I is unchanged.
	sei
	sei
	cli
	cli
	rts

	ldaa #$10
	tap
	tap
	clra
	rts

; NOP, keep and locked code remain.
	nop
	cmpa #42 ;@keep
	;@opt off
	cmpa #42
	cmpa #43
	;@opt on
	rts
