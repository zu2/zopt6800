	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
	.export Test7
	.export Test8
; The same comparison reaches both paths.
	cmpa #5
	bcs L1
	ins
L1:	bne L2
	ldaa #5
	staa result
L2:	rts

; Only common flags survive: C changes on one path.
Test2:
	cmpa #5
	bcc L3
	clc
L3:	bne L4
	ldaa #5
	staa result
L4:	rts

; C is no longer a comparison flag on one incoming path.
Test3:
	cmpa #127
	beq L16
	sec
L16:	bcc L17
	tsta
	jmi unknown
L17:	rts

; Different comparisons reach a join.
Test4:
	tstb
	bmi L5
	cmpa #5
	bra L6
L5:	cmpa #6
L6:	bne L7
	ldaa #5
	staa result
L7:	rts

; One path changes the compared register.
Test5:
	cmpa #5
	bcs L8
	pula
L8:	bne L9
	ldaa #5
	staa result
L9:	rts

; CPX survives both paths.
Test6:
	cpx #$1234
	bcc L10
	ins
L10:	bne L11
	ldx #$1234
	stx result
L11:	rts

; BIT survives both paths.
Test7:
	ldaa #128
	bita value
	bcc L12
	ins
L12:	beq L13
	ldab value
	jpl fail
L13:	rts

; Back edge changes the comparison.
Test8:
	cmpa #5
L14:	bne L15
	ldaa #5
	staa result
L15:	cmpa #6
	bra L14

fail:	staa error
	rts
unknown:	stab result
	rts
