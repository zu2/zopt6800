	.export shift ;@call in X,B out B keeps X
	.export partial ;@call in X,B out none keeps X
	.export branch ;@call in X,C out none keeps X
	.export copy ;@call in A out B keeps A
	.export flags ;@call in none out none keeps C,Z
	.export caller ;@call in none out none keeps X
	.export tail ;@call in none out none keeps X
	.export half ;@call in A out none keeps H,C
	.code
shift:
	stx @tmp1
	tsx
loop:
	dec 2,x
	bne loop
	ldx @tmp1
	rts
partial:
	stx @tmp1
	stab @tmp1+1
	ldx @tmp1
	rts
branch:
	stx @tmp1
	tsx
	bcs done
	ldx @tmp1
done:
	rts
copy:
	tab
	clra
	tba
	rts
flags:
	sec
	rts
caller:
	jsr save
	rts
tail:
	jmp destroy
half:
	adda #1
	rts
