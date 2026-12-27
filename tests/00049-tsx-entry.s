	.export _f
	tsx
	stx saved
_f:
	tsx
	stx saved
	ldaa #<L1
L1:
	tsx
;@opt off
	tsx
;@opt on
	tsx
	tsx ;@opt off
	rts
