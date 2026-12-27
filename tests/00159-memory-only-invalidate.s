; A later byte store replaces the memory-only value.
	clr buf
	inc buf
	stab buf
	tst buf
	jeq unknown
	rts

; STX overlaps the second byte of a memory-only value.
	clr buf
	stx buf-1
	tst buf
	jne unknown
	rts

; Numeric absolute stores may overlap symbolic memory.
	clr buf
	stab $1000
	tst buf
	jne unknown
	rts

; Indexed locations depend on X.
	tsx
	clr 0,x
	inx
	tst 0,x
	jne unknown
	rts

; Stack release discards memory-only stack locations.
	tsx
	clr 0,x
	ins
	tst 0,x
	jne unknown
	rts

; Calls discard memory even when registers are preserved.
	clr buf
	jsr sub
	tst buf
	jne unknown
	rts

; A non-overlapping store preserves the memory-only value.
	clr buf
	stab buf+1
	tst buf
	jne fail
	rts

fail:	staa error
	rts
unknown:	stab result
	rts
