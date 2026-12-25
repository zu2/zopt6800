; C = 0: BHI -> BNE
	tstb
	bhi L1
	inca
L1:	rts

; C = 0: JLS -> JEQ
	tstb
	jls L2
	inca
L2:	rts

; V = 0: BGE -> BPL
	clv
	bge L3
	inca
L3:	rts

; V = 1: BLT -> BPL
	sev
	blt L4
	inca
L4:	rts

; N = 0: BLT -> BVS
	lsrb
	blt L5
	inca
L5:	rts

; N = 0, V and Z unknown: BLE unchanged
	lsrb
	ble L6
	inca
L6:	rts

; C = 0: BCS never taken
	clc
	bcs L7
	inca
L7:	rts

; C = 1: JCS -> JMP
	sec
	jcs L8
	inca
	.ds 128
L8:	rts

; Z = 1: BLE -> BRA
	clra
	ble L9
	incb
	.byte 0
L9:	rts

; Z = 1: BGT never taken
	clrb
	bgt L10
	inca
L10:	rts

; Different C on incoming paths
	tstb
	beq L11
	sec
L11:	bcc L12
	inca
L12:	rts

; Preserve locked branches
	clc
;@opt off
	bcs L13
	inca
L13:
;@opt on
	rts

; V must be cleared even if B is unchanged
	stab buf
	sev
	ldab buf
	tpa
	rts
