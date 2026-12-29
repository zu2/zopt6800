	.export Test2
	.export Test3
	.export Test4
	.export Test5
; CMPA and CMPB compare the same Value.
	tab
	bcs L1
	cmpa #42
	bra L2
L1:	cmpb #42
L2:	bne L3
	ldaa #42
	staa result
L3:	rts

; CMPA and CBA compare the same Values.
Test2:
	ldab #42
	bcs L4
	cmpa #42
	bra L5
L4:	cba
L5:	bne L6
	ldaa #42
	staa result
L6:	rts

; BITA and BITB test the same Value.
Test3:
	tab
	bcs L7
	bita #$80
	bra L8
L7:	bitb #$80
L8:	beq L9
	tsta
	jpl fail
	staa result
L9:	rts

; CMPA and BITB do not have the same meaning.
Test4:
	tab
	bcs L10
	cmpa #$80
	bra L11
L10:	bitb #$80
L11:	bne L12
	tsta
	jmi fail
	staa result
L12:	rts

; CMPA and CPX do not have the same width.
Test5:
	ldaa ptr
	ldx ptr
	bcs L13
	cmpa #$12
	bra L14
L13:	cpx #$1234
L14:	bne L15
	ldab ptr+1
	cmpb #$34
	jne fail
	staa result
L15:	rts

fail:	staa error
	rts
