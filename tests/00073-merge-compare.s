	cmpa #7
	jeq dead
	suba #7
	cmpb #48
	bcs dead
	subb #<48
	bita #$0f
	jne dead
	anda #15
	bitb #128
	beq dead
	andb #128
	rts
dead:
	clra
	clrb
	rts

	cmpa #11
	beq live
	suba #11
	bitb #2
	jne fork
	andb #2
	cmpa #3
	bne external
	suba #3
	cmpa #4
	beq dead
	suba #5
	bita #6
	jeq dead
	andb #6
	cmpb #7
	bne dead
entry:
	subb #7
	cmpa port
	beq dead
	suba port
	rts
fork:
	bne dead
	stab buf
live:
	staa buf
	bra entry

	ldaa value
	cmpa #9
	beq reload
	suba #9
	staa result
reload:
	ldaa value
	rts
