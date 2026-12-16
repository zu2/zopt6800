CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic

zopt6800: zopt6800.c instruction.c instruction.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ zopt6800.c instruction.c $(LDLIBS)

test: zopt6800
	sh tests/flag-limit.sh ./zopt6800
	sh tests/jump-range.sh ./zopt6800
	sh tests/check.sh ./zopt6800

test-fail-fast: zopt6800
	sh tests/check.sh ./zopt6800 --fail-fast

test-%: tests/%.s zopt6800
	sh tests/check.sh ./zopt6800 "$<"

clean:
	rm -f zopt6800

.PHONY: test test-fail-fast clean
