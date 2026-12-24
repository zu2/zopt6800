	.export foo ;@call in X out B keeps B
	.export bar ;@call in A,A out none
	.code
foo:
bar:	rts
