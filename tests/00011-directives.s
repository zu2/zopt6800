        .setcpu 6800
        .code
        code
        abs
        .abs
        .org 4096
        org 8192
        data
        .data
        .byte 1,2
        defb 3
        .word 4
        defw 5
        .ascii /a;b/
        defm ;a b;
        bss
        .bss
        .ds 1
        .blkb 2
        defs 3
        discard
        .discard
        common
        .common
        zp
        .zp
        .literal
        .commondata
        .buffers
foo     equ 1
bar     .equ 2 ; value
        export foo
        .export bar
