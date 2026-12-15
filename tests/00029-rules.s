	ldaa a ; note
	ldab b
	ldaa c
L1:	ldab d
;@opt off
	ldaa e
	ldab f
;@opt on
	nop
	nop ; removed
