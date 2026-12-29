	.export copies ;@call in A,C out none keeps A
	.export step ;@call in X out none keeps X
	.export carry ;@call in C out none keeps C
	.export overwrite ;@call in A,B out none keeps A
	.export partial ;@call in B,X out none keeps X
	.export common1 ;@call in X out none keeps X
	.export common2 ;@call in X out none keeps X
	.export loop ;@call in B,X out none keeps X
	.export unreachable ;@call in none out none keeps X
	.export tail_ok ;@call in X out none keeps X
	.export tail_bad ;@call in X out none keeps X
	.export tpa_tap ;@call in H,N,Z,V,C out none keeps H,N,Z,V,C
	.export index ;@call in A,X out none keeps A
	.export index_bad ;@call in A,X out none keeps A
	.export opaque ;@call in none out none keeps X
	.export split ;@call in A,B,C out none keeps A
	.export alias ;@call in A,B,X out none keeps A
	.export symbol_index ;@call in A,B out none keeps A
	.export forever ;@call in none out none keeps A
	.export unknown ;@call in X out none keeps A
	.export copy_b ;@call in B out A keeps B
	.code
copies:
	staa @tmp1
	tab
	bcs L1
	tba
	rts
L1:
	ldaa @tmp1
	rts
step:
	inx
	dex
	rts
carry:
	bcc L2
	sec
L2:
	rts
overwrite:
	staa @tmp1
	stab @tmp1
	ldaa @tmp1
	rts
partial:
	stx @tmp1
	stab @tmp1+1
	ldx @tmp1
	rts
common1:
	stx @tmp1
	tsx
	bra tail
common2:
	stx @tmp1
	ldx #1
tail:
	ldx @tmp1
	rts
loop:
	stx @tmp1
	tsx
L3:
	decb
	bne L3
	ldx @tmp1
	rts
unreachable:
	clc
	bcs L4
	rts
L4:
	ldx #0
	rts
tail_ok:
	jmp save
tail_bad:
	jmp destroy
tpa_tap:
	tpa
	tap
	rts
index:
	staa 0,x
	clra
	ldaa 0,x
	rts
index_bad:
	staa 0,x
	inx
	ldaa 0,x
	rts
opaque:
	.byte 0
	rts
split:
	staa @tmp1
	bcs L5
	ldaa @tmp1
	rts
L5:
	stab @tmp1
	ldaa @tmp1
	rts
alias:
	staa _saved
	stab 0,x
	clra
	ldaa _saved
	rts
symbol_index:
	staa _saved
	ldx #_saved
	stab 0,x
	clra
	ldaa _saved
	rts
forever:
	clra
	bra forever
unknown:
	jmp 0,x
copy_b:
	tba
	clrb
	tab
	rts
