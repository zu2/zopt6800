	.export add ;@call in B out B
	.export pass ;@call in none out A
	.export test ;@call in Z out none
	.export indirect ;@call in none out none
	.export tail ;@call in B out X
	.export caller ;@call in none out B
	.export callee ;@call in B out B
	.code
add:
	adcb #0
pass:
	rts
test:
	beq done
	tsta
done:
	jmp unknown
indirect:
	jmp 0,x
tail:
	jmp save
caller:
	jsr callee
	rts
callee:
	rts
