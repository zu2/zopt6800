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
	.export Test25
; Overwritten compares and tests.
	cmpa #42
	cmpa #43
	rts

Test2:
	cba
	clra
	rts

Test3:
	cpx #$1234
	ldaa #1
	rts

; LDAA does not overwrite C.
Test4:
	cmpa #42
	ldaa #1
	rts

Test5:
	bita #$80
	ldaa #1
	rts

; One SEC must remain.
Test6:
	sec
	sec
	adca #0
	rts

Test7:
	sec
	clc
	rts

Test8:
	sev
	sev
	rts

Test9:
	clv
	clv
	rts

; Both edges supply C.
Test10:
	beq L1
	sec
	sec
	bra L2
L1:	clc
	clc
L2:	adca #0
	rts

; The back edge also needs C.
Test11:
	ldab count
L3:	sec
	sec
	adca #0
	decb
	bne L3
	rts

; Calls preserving, reading and changing C.
Test12:
	sec
	jsr keep_c
	sec
	adca #0
	rts

Test13:
	sec
	sec
	jsr read_c
	sec
	adca #0
	rts

Test14:
	sec
	jsr clobber
	sec
	adca #0
	rts

; An unknown call may read C.
Test15:
	sec
	sec
	jsr unknown
	rts

; Tracked memory reads.
Test16:
	cmpa value
	clra
	rts

Test17:
	tst 0,x
	clra
	rts

Test18:
	bitb value
	ldab #1
	rts

; Numeric absolute reads and memory writes remain.
Test19:
	cmpa $8000
	clra
	rts

Test20:
	tst $8000
	clra
	rts

Test21:
	staa value
	clra
	rts

Test22:
	inc value
	clra
	rts

; I writes remain even when I is unchanged.
Test23:
	sei
	sei
	cli
	cli
	rts

Test24:
	ldaa #$10
	tap
	tap
	clra
	rts

; NOP, keep and locked code remain.
Test25:
	nop
	cmpa #42 ;@keep
	;@opt off
	cmpa #42
	cmpa #43
	;@opt on
	rts
