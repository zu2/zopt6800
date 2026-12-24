	.export load ;@call in X, out @long, keeps A,X
	.export table
	.export save ; store
	.data
table:	.byte 0
	.code
load:
local:	inca
save:
late:	rts
	.export late
	.export copy ;@call in A out B
copy:	tab
	rts
	.export other ;@call in B out A keeps X
other:	tba
	rts
