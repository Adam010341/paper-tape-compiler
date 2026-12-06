# PC build of the shared core: unit tests, a command-line tool, and a fuzz run
# against an independent Python version of the compiler.
CC      ?= gcc
CFLAGS  ?= -std=c99 -O1 -g -Wall -Wextra -Wconversion -pedantic -fsanitize=address,undefined -I../common
CORE    := ../common/tape.c ../common/compiler.c ../common/vm.c ../common/reader.c ../common/cells.c

all: test_core tapec

test_core: test_core.c $(CORE) ../common/*.h
	$(CC) $(CFLAGS) -o $@ test_core.c $(CORE)

tapec: tapec.c $(CORE) ../common/*.h
	$(CC) $(CFLAGS) -o $@ tapec.c $(CORE)

test: test_core tapec
	./test_core
	python3 fuzz.py 200000

clean:
	rm -f test_core tapec

.PHONY: all test clean
