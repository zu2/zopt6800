#!/bin/sh
set -eu
opt=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0

# Four elements after TSTB: JEQ, the label, CLRA and CLRB.
printf 'ldab value\ntstb\njeq L1\nclrb\nL1: clra\n' > "$tmp/in"

opcode=tstb
check()
{
    expected=$1
    shift
    "$opt" "$@" < "$tmp/in" > "$tmp/out"
    test "$(grep -c "$opcode" "$tmp/out")" -eq "$expected"
}

invalid()
{
    status=0
    "$opt" "$@" </dev/null 2>/dev/null || status=$?
    test "$status" -eq 2
}

check 1 --flag-liveness-limit 0
check 1 --flag-liveness-limit=3
check 0 --flag-liveness-limit 4
check 0 --flag-liveness-limit=128
check 1 --dump --flag-liveness-limit=128

printf 'ldab value\nclc\ntstb\nadca #0\n' > "$tmp/in"
check 1 --flag-liveness-limit 0
check 0 --flag-liveness-limit 1

opcode=cpx
printf 'ldx ptr\ntsx\ncpx #0\ntpa\n' > "$tmp/in"
check 1 --flag-liveness-limit 0
printf 'ldx ptr\nins\ncpx #0\ntpa\n' > "$tmp/in"
check 0 --flag-liveness-limit 0

# INX changes Z. NOP and CLRA must both fit in the search limit.
opcode=ldab
printf 'stab buf\ninx\nldab buf\nnop\nclra\n' > "$tmp/in"
check 1 --flag-liveness-limit 0
check 1 --flag-liveness-limit 1
check 0 --flag-liveness-limit 2

opcode=clrb
printf 'ldab #0\nclra\n' > "$tmp/in"
check 0 --flag-liveness-limit 0
check 1 --flag-liveness-limit 1

invalid --flag-liveness-limit
invalid --flag-liveness-limit=
invalid --flag-liveness-limit -1
invalid --flag-liveness-limit 129
invalid --flag-liveness-limit 1x
invalid --rules extra
