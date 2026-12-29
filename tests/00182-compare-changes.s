	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
; CLRB leaves CMPA flags unchanged.
	cmpa #64
	bne L1
	clrb
L1:	cmpa #64
	rts

; N/V survive STAA, Z does not.
Test2:
	cmpa #64
	bne L2
	staa saved
L2:	blt L3
	bita #64
	jeq fail
	staa result
L3:	rts

; Z no longer equals CMPA's Z.
Test3:
	cmpa #64
	bne L4
	ldab #1
L4:	cmpa #64
	rts

; CLRA leaves CPX flags unchanged.
Test4:
	cpx #$4000
	bne L5
	clra
L5:	cpx #$4000
	rts

; CPX N/V survive STX on equality path, Z changes.
Test5:
	cpx #$4000
	bne L6
	stx saved
L6:	blt L7
	stx ptr
	ldaa ptr
	bita #64
	jeq fail
	staa result
L7:	rts

; New Z is not comparison equality.
Test6:
	cmpa #64
	beq L8
	clrb
L8:	bne fail
	ldaa #64
	staa result
	rts

; CPX Z changes.
Test7:
	cpx #$4000
	bne L9
	ldab #1
L9:	cpx #$4000
	rts

; A real change to V invalidates the signed comparison.
Test8:
	cmpa #64
	bne L10
	sev
L10:	bge L11
	bita #128
	jeq fail
	staa result
L11:	rts

fail:	staa error
	rts
