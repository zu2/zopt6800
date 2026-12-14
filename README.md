# zopt6800

MC6800 assembly optimizer for chibicc-6800.

    make
    make test
    ./zopt6800 < input.s > output.s
    ./zopt6800 --dump < input.s

Dump format: `line|label|opcode|operand|comment`

Instructions add `|name|mode|bytes|cycles|read|write|flow`.
Bxx and Jxx add `|inverse`. Jxx cycles are `not taken/taken`.
Directives add `|name`.
