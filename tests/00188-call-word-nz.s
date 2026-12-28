; Both X and Z survive the call.
	ldx ptr
	jsr keep_xz
	bne L1
	cpx #0
	jne fail
	stx result
L1:	rts

; X survives, but Z may describe another value.
	ldx ptr
	jsr keep_x
	bne L2
	cpx #0
	jne fail
	stx result
L2:	rts

; Z survives, but X may have changed.
	ldx ptr
	jsr keep_z
	bne L3
	cpx #0
	jne fail
	stx result
L3:	rts

; Neither X nor Z survives.
	ldx ptr
	jsr keep_b
	bne L4
	cpx #0
	jne fail
	stx result
L4:	rts

fail:	staa error
	rts
