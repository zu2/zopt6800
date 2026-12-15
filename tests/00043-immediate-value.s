	ldab #<symbol
	adda #1+0
	subb #>256+1
	addb #257
	ldaa #<65536
	eorb #$ff ;@keep
;@opt off
	ldab #0
;@opt on
	aba
