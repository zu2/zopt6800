	.export Test2
	.export Test3
	.export Test4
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

Test2:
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
	psha
	pshb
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

Test3:
	ldaa value
	cmpa #9
	beq reload
	suba #9
	staa result
reload:
	ldaa value
	rts

Test4:
	cmpa @tmp
	bne done
	cmpa @tmp
	ldab value
	cmpb #7
	jcs done
	ldab value
	cmpb #7
	jne done
	cpx ptr
	beq done
	cpx ptr
	bita 2,x
	jeq done
	bita 2,x
	bitb #8
	jne external
	bitb #8
	cmpb #1
	bne done
	cmpb #2
done:
	rts
