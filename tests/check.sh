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

check()
{
    expected=${1%.s}.fail
    if [ -f "$expected" ]; then
        status=0
        "$opt" < "$1" > "$tmp/out" 2> "$tmp/err" || status=$?
        test "$status" -eq 1 || return 1
        test ! -s "$tmp/out" || return 1
        diff -u "$expected" "$tmp/err" || return 1
        return 0
    fi
    expected=${1%.s}.dump
    if [ ! -f "$expected" ]; then
        echo "Missing $expected" >&2
        return 1
    fi
    err=${1%.s}.err
    if [ ! -f "$err" ]; then
        err=/dev/null
    fi
    "$opt" < "$1" > "$tmp/out" 2> "$tmp/err" || return 1
    diff -u "$err" "$tmp/err" || return 1
    cmp "$1" "$tmp/out" || return 1
    "$opt" --dump < "$1" > "$tmp/actual.dump" 2> "$tmp/err" || return 1
    diff -u "$err" "$tmp/err" || return 1
    diff -u "$expected" "$tmp/actual.dump"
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
