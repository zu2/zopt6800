        ldaa 12 , x ; index
        ldab ,x
        ldx , X
        ldab #' ' ; space
        ldaa #foo + 1
        .ascii /hello world/ ; text
        defm ;a b; ; end
        ldab 12, x
        ldaa 0,x
