	ldaa #0 ; zero
	ldab #<256
	adda #>256
	addb #<1
	suba #1
	subb #<257
	adda #-1
	addb #<255
	suba #$ff
	subb #0xFF
	anda #>1
	andb #<0
	eora #<-1
	eorb #$FF
	aba
