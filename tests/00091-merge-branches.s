	cmpb #10
	jcs End
	cmpb #10
	beq End
	nop
	blt End
	jeq End
	nop
	bcs Skip
	jne End
Skip:	nop
	jlt Next
	bne End
Next:	nop
	beq Done
	bra End
Done:	nop
	bcs End
	bhi End
	nop
	bls A
	bcs End
A:	nop
	bls B
	bcs End
	nop
B:	nop
	bcc C
	jcs End
	.byte 0
C:	nop
	bcc D
	jcs C
	nop ; dead
D:	nop
	beq End
	bne End
	.byte 0
End:	rts
