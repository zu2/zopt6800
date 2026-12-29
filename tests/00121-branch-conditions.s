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
; C = 0: BHI -> BNE
	tstb
	bhi L1
	inca
L1:	rts

; C = 0: JLS -> JEQ
Test2:
	tstb
	jls L2
	inca
L2:	rts

; V = 0: BGE -> BPL
Test3:
	clv
	bge L3
	inca
L3:	rts

; V = 1: BLT -> BPL
Test4:
	sev
	blt L4
	inca
L4:	rts

; N = 0: BLT -> BVS
Test5:
	lsrb
	blt L5
	inca
L5:	rts

; N = 0, V and Z unknown: BLE unchanged
Test6:
	lsrb
	ble L6
	inca
L6:	rts

; C = 0: BCS never taken
Test7:
	clc
	bcs L7
	inca
L7:	rts

; C = 1: JCS -> JMP
Test8:
	sec
	jcs L8
	inca
	.ds 128
L8:	rts

; Z = 1: BLE -> BRA
Test9:
	clra
	ble L9
	incb
	.byte 0
L9:	rts

; Z = 1: BGT never taken
Test10:
	clrb
	bgt L10
	inca
L10:	rts

; Different C on incoming paths
Test11:
	tstb
	beq L11
	sec
L11:	bcc L12
	inca
L12:	rts

; Preserve locked branches
Test12:
	clc
;@opt off
	bcs L13
	inca
L13:
;@opt on
	rts

; V must be cleared even if B is unchanged
Test13:
	stab buf
	sev
	ldab buf
	tpa
	rts
