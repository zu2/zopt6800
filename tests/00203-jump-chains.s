	.export Start
	.export Hop
	.export Pad
	.export End
	.export Call
	.export Sub
	.export A
	.export B
	.export Pad2

Start:
	beq Hop
	jcs Hop
	rts
Hop:
	bra End
Pad:
	nop
End:
	rts

Call:
	beq Sub
	bsr Sub
Sub:
	rts

A:
	bra B
Pad2:
	nop
B:
	jmp A
