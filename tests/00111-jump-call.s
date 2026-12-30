	ldx #123
	ldaa #1
	ldab #2
	jmp save
	.export f1
f1:
	ldaa #3
	ldab #4
	jmp load
	.export f2
f2:
	ldaa #5
	jmp other
	.export f3
f3:
	ldaa #6
	bra load_near
	.export f4
f4:
	ldaa #7
	jmp 0,x
load_near equ f1
