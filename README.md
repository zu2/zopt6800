# zopt6800

MC6800 assembly optimizer for chibicc-6800.

    make
    make test
    ./zopt6800 < input.s > output.s
    ./zopt6800 chibicc.rules < input.s > output.s
    ./zopt6800 chibicc.rules chibicc_O2.rules < input.s > output.s
    ./zopt6800 --dump < input.s
