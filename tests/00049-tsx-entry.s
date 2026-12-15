	.export _f
	tsx
_f:
	tsx
	ldaa #<L1
L1:
	tsx
;@opt off
	tsx
;@opt on
	tsx
	tsx ;@opt off
	rts
