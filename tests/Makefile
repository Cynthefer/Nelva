# Nelva - tests
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

include ../config.mk

TEST_DIR  := $(CURDIR)/build
TESTS     := $(wildcard test_*.c)
TEST_BINS := $(patsubst %.c,$(TEST_DIR)/%,$(TESTS))

CORE_SRCS := ../src/core/result.c ../src/core/log.c ../src/core/time.c ../src/core/arena.c ../src/core/mem.c
AUDIO_SRCS := ../src/audio/ring.c
DSP_SRCS := ../src/dsp/gain.c
ASM_SRCS := ../build/obj/asm/x86_64/gain_avx2.o ../build/obj/asm/x86_64/gain_sse42.o

$(TEST_DIR)/%: %.c $(CORE_SRCS) $(AUDIO_SRCS) $(DSP_SRCS) $(ASM_SRCS)
	$(CC) $(CFLAGS) -I../include -I../build/gen $^ -o $@ $(LIBS)

.PHONY: all clean

all: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do echo "  [RUN] $$t"; $$t; done

$(TEST_DIR)/%: %.c $(CORE_SRCS) ../build/gen/nelva_version.h
	@mkdir -p $(TEST_DIR)
	$(CC) $(CFLAGS) -I../include -I../build/gen $^ -o $@ $(LIBS)

clean:
	rm -rf $(TEST_DIR)