#!/bin/sh
set -eu

opt=$1
shift
fail_fast=false
if [ "${1-}" = --fail-fast ]; then
    fail_fast=true
    shift
fi
if [ "$#" -eq 0 ]; then
    set -- "$(dirname "$0")"/*.s
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0

run()
{
    for file in "$base.rules" "$base".[0-9].rules; do
        if [ -f "$file" ]; then
            set -- "$@" "$file"
        fi
    done
    "$opt" "$@"
}

check()
{
    base=${1%.s}
    expected=$base.fail
    want=1
    if [ -f "$base.lint" ]; then
        expected=$base.lint
        want=0
    elif [ -f "$base.lint.fail" ]; then
        expected=$base.lint.fail
    fi
    if [ -f "$expected" ]; then
        input=$1
        set --
        if [ "$expected" != "$base.fail" ]; then
            set -- --lint
        fi
        status=0
        run "$@" < "$input" > "$tmp/out" 2> "$tmp/err" || status=$?
        test "$status" -eq "$want" || return 1
        test ! -s "$tmp/out" || return 1
        diff -u "$expected" "$tmp/err" || return 1
        return 0
    fi
    err=$base.err
    if [ ! -f "$err" ]; then
        err=/dev/null
    fi
    if [ -f "$base.regs" ]; then
        expected=$base.regs
        run --dump-registers < "$1" > "$tmp/out" 2> "$tmp/err" || return 1
    elif [ -f "$base.dump" ]; then
        expected=$base.dump
        run --dump < "$1" > "$tmp/out" 2> "$tmp/err" || return 1
    elif [ -f "$base.out" ]; then
        expected=$base.out
        run < "$1" > "$tmp/out" 2> "$tmp/err" || return 1
    else
        echo "Missing .regs, .dump or .out for $1" >&2
        return 1
    fi
    diff -u "$err" "$tmp/err" || return 1
    diff -u "$expected" "$tmp/out"
}

passed=0
failed=0
for src do
    if check "$src"; then
        passed=$((passed + 1))
        printf 'PASS %s\n' "${expected##*/}"
    else
        failed=$((failed + 1))
        printf 'FAIL %s\n' "${src##*/}"
        if "$fail_fast"; then
            break
        fi
    fi
done
printf '%s passed, %s failed\n' "$passed" "$failed"
test "$failed" -eq 0
