	.export Test2
	ldab #<symbol
	adda #1+0
	psha
	subb #>256+1
	addb #257
	ldaa #<65536
	eorb #$ff ;@keep
;@opt off
	ldab #0
;@opt on
	aba

	ldaa #>255+1
	staa a
	ldaa #1
	staa b
	ldab #<$ff81+5-1
	stab c
	ldab #$85
	stab d
	ldx #-1+1
	stx e
	ldx #$ffff+1
	stx f
	ldaa #<1+buf
	staa g
	ldaa #1
	staa h
	rts

Test2:
	subb #<2+-1
	cmpa #0
	rts
