CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic

zopt6800: zopt6800.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

test: zopt6800
	sh tests/check.sh ./zopt6800

test-fail-fast: zopt6800
	sh tests/check.sh ./zopt6800 --fail-fast

test-%: tests/%.s zopt6800
	sh tests/check.sh ./zopt6800 "$<"

clean:
	rm -f zopt6800

.PHONY: test test-fail-fast clean
