	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
; SEC: N == V. CLV: N unknown.
	bge L1
	rts
L1:	sec
	jlt fail
	jcc fail
	clv
	jlt unknown
	rts

; BLS / CLC: Z unknown.
Test2:
	bhi L2
	clc
	jeq unknown
	rts
L2:	rts

; BLS / SEV: C=0 => Z=1.
Test3:
	bls L3
	rts
L3:	sev
	bcc L4
	rts
L4:	jne fail
	jvc fail
	rts

; Merge: C=0 || Z=1.
Test4:
	bcc L5
	beq L5
	rts
L5:	bcc L6
	jne fail
L6:	rts

; TAP $10/$28: N distinguishes H/I.
Test5:
	bcs L7
	ldaa #$10
	tap
	bra L8
L7:	ldaa #$28
	tap
L8:	bpl L9
	tpa
	cmpa #$e8
	jne fail
	rts
L9:	tpa
	cmpa #$d0
	jne fail
	rts

; CPX BGT: XH == $12 possible.
Test6:
	ldaa #$12
	staa ptr
	ldab value
	stab ptr+1
	ldx ptr
	cpx #$1234
	bgt L10
	rts
L10:	stx result
	ldaa ptr
	cmpa #$12
	jne fail
	rts

; CPX / INX: N/V unchanged.
Test7:
	cpx #$4000
	blt L11
	rts
L11:	inx
	jge fail
	stx result
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
