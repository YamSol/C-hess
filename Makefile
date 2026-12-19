# Thin front door. nob.c owns the real build.
#
#   make            build debug
#   make run        build debug and launch (ARGS="..." is forwarded)
#   make test       build and run tests
#   make release    build optimized
#   make relay      build the relay server
#   make run-relay  build and launch the relay (ARGS="--port 7777")
#   make clean      remove build/

CC ?= cc
EXE := $(if $(filter Windows_NT,$(OS)),.exe,)
NOB := nob$(EXE)

.PHONY: all build run test release relay run-relay clean

all: $(NOB)
	@./$(NOB) $(ARGS)

build: all

run: $(NOB)
	@./$(NOB) run $(ARGS)

test: $(NOB)
	@./$(NOB) test

release: $(NOB)
	@./$(NOB) release

relay: $(NOB)
	@./$(NOB) relay

run-relay: $(NOB)
	@./$(NOB) run-relay $(ARGS)

clean: $(NOB)
	@./$(NOB) clean

$(NOB): nob.c nob.h
	$(CC) -std=c11 -O2 -Wall -Wextra -o $@ nob.c
