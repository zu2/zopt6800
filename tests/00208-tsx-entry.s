L1:
	tsx
	dex
	inx
	inc 0,x
	bne L1
	rts

	.code
L2:
	tsx
	inc 0,x
	bne L2
	rts

	.export End
L3:
	tsx
	inc 0,x
	bne L3
	rts

End:
	rts
