#!/bin/sh
set -eu
opt=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0

nops()
{
    awk -v n="$1" 'BEGIN { for (i = 0; i < n; i++) print " nop" }'
}

check()
{
    "$opt" > "$tmp/out"
    grep -q "^[[:space:]]*$1[[:space:]]*End$" "$tmp/out"
}

forward()
{
    printf ' .export Start\n jmp End\nStart:\n'
    nops "$1"
    printf 'End: rts\n'
}

backward()
{
    printf 'End:\n'
    nops "$1"
    printf ' jmp End\n'
}

forward 127 | check bra
forward 128 | check jmp
backward 126 | check bra
backward 127 | check jmp

# Shortening the inner JMP reduces the outer displacement from 128 to 127.
{
    printf ' .export Start\n jmp End\nStart:\n'
    nops 125
    printf ' jmp Start\nEnd: rts\n'
} | check bra
