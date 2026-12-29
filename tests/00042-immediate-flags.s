	.export Test2
	ldab #0
	rolb
	subb #1
	sbca #0
	addb #1
	clc
	daa
	adda #1
	tpa
	addb #1
	jsr half
	subb #1
	jsr half
	adda #1
	jsr func
	eorb #255
	bcs L1
	clrb
L1:
	addb #1
	rts

Test2:
	anda #0
	adcb #1
	inca
	andb #<256
	adca #1
	anda #1
	andb #0 ;@test
;@opt off
	anda #0
;@opt on
	rts
