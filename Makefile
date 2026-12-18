# Thin front door. nob.c owns the real build.
#
#   make            build debug
#   make run        build debug and launch
#   make test       build and run tests
#   make release    build optimized
#   make clean      remove build/

CC ?= cc
EXE := $(if $(filter Windows_NT,$(OS)),.exe,)
NOB := nob$(EXE)

.PHONY: all build run test release clean

all: $(NOB)
	@./$(NOB)

build: all

run: $(NOB)
	@./$(NOB) run

test: $(NOB)
	@./$(NOB) test

release: $(NOB)
	@./$(NOB) release

clean: $(NOB)
	@./$(NOB) clean

$(NOB): nob.c nob.h
	$(CC) -std=c11 -O2 -Wall -Wextra -o $@ nob.c
