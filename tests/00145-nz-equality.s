	.export Test2
	.export Test3
	.export Test4
	.export Test5
	.export Test6
; STAB sets N/Z for A too. PULB does not change A or CCR.
	ldaa value
	ldab value
	stab result
	pulb
	clc
	jsr read_c
	tsta
	beq L1
	stab result
L1:	rts

; STAA sets N/Z for B too.
Test2:
	tba
	staa result
	pula
	clc
	jsr read_c
	tstb
	bmi L2
	staa result
L2:	rts

; C remains unknown, so TSTA must stay.
Test3:
	tab
	stab result
	pulb
	tsta
	beq L3
	stab result
L3:	rts

; A changes, so its old N/Z no longer apply.
Test4:
	tab
	stab result
	pula
	clc
	tsta
	beq L4
	stab result
L4:	rts

; Z=1 records B=0 even after changing A.
Test5:
	tba
	staa result
	pula
	bne L5
	ldab #0
	stab result
L5:	rts

; STAB sets N/Z for A even after B is changed.
Test6:
	ldaa value
	tab
	stab result
	pulb
	clc
	jsr read_c
	tsta
	beq L6
	stab result
L6:	rts
