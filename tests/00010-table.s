        nop
        tap
        tpa
        inx
        dex
        clv
        sev
        clc
        sec
        cli
        sei
        sba
        cba
        tab
        tba
        daa
        aba
L18: bra L18
L19: bhi L19
L20: bls L20
L21: bcc L21
L22: bcs L22
L23: bne L23
L24: beq L24
L25: bvc L25
L26: bvs L26
L27: bpl L27
L28: bmi L28
L29: bge L29
L30: blt L30
L31: bgt L31
L32: ble L32
        tsx
        ins
        pula
        pulb
        des
        txs
        psha
        pshb
        rts
        rti
        wai
        swi
        nega
        coma
        lsra
        rora
        asra
        asla
        rola
        deca
        inca
        tsta
        clra
        negb
        comb
        lsrb
        rorb
        asrb
        aslb
        rolb
        decb
        incb
        tstb
        clrb
        neg 12,x
        neg 4096
        com 12,x
        com 4096
        lsr 12,x
        lsr 4096
        ror 12,x
        ror 4096
        asr 12,x
        asr 4096
        asl 12,x
        asl 4096
        rol 12,x
        rol 4096
        dec 12,x
        dec 4096
        inc 12,x
        inc 4096
        tst 12,x
        tst 4096
        jmp 12,x
        jmp 4096
        clr 12,x
        clr 4096
        suba #1
        suba @12
        suba 12,x
        suba 4096
        cmpa #1
        cmpa @12
        cmpa 12,x
        cmpa 4096
        sbca #1
        sbca @12
        sbca 12,x
        sbca 4096
        anda #1
        anda @12
        anda 12,x
        anda 4096
        bita #1
        bita @12
        bita 12,x
        bita 4096
        ldaa #1
        ldaa @12
        ldaa 12,x
        ldaa 4096
        eora #1
        eora @12
        eora 12,x
        eora 4096
        adca #1
        adca @12
        adca 12,x
        adca 4096
        oraa #1
        oraa @12
        oraa 12,x
        oraa 4096
        adda #1
        adda @12
        adda 12,x
        adda 4096
        cpx #1
        cpx @12
        cpx 12,x
        cpx 4096
L90: bsr L90
        lds #1
        lds @12
        lds 12,x
        lds 4096
        staa @12
        staa 12,x
        staa 4096
        sts @12
        sts 12,x
        sts 4096
        jsr 12,x
        jsr 4096
        subb #1
        subb @12
        subb 12,x
        subb 4096
        cmpb #1
        cmpb @12
        cmpb 12,x
        cmpb 4096
        sbcb #1
        sbcb @12
        sbcb 12,x
        sbcb 4096
        andb #1
        andb @12
        andb 12,x
        andb 4096
        bitb #1
        bitb @12
        bitb 12,x
        bitb 4096
        ldab #1
        ldab @12
        ldab 12,x
        ldab 4096
        eorb #1
        eorb @12
        eorb 12,x
        eorb 4096
        adcb #1
        adcb @12
        adcb 12,x
        adcb 4096
        orab #1
        orab @12
        orab 12,x
        orab 4096
        addb #1
        addb @12
        addb 12,x
        addb 4096
        ldx #1
        ldx @12
        ldx 12,x
        ldx 4096
        stab @12
        stab 12,x
        stab 4096
        stx @12
        stx 12,x
        stx 4096
        jhi external
        jls external
        jcc external
        jcs external
        jne external
        jeq external
        jvc external
        jvs external
        jpl external
        jmi external
        jge external
        jlt external
        jgt external
        jle external
