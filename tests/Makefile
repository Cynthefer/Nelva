# Nelva - tests Makefile
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT

include ../config.mk

TEST_BIN_DIR := $(CURDIR)/build
TESTS        := $(wildcard test_*.c)
TEST_BINS    := $(patsubst %.c,$(TEST_BIN_DIR)/%,$(TESTS))

# Include the core source files required by tests
CORE_SRCS    := ../src/core/result.c ../src/core/memory.c ../src/core/log.c ../src/core/time.c
CORE_SRCS    := ../src/core/result.c ../src/core/memory.c ../src/core/log.c ../src/core/time.c
AUDIO_SRCS   := ../src/audio/ring.c
ALL_SRCS     := $(CORE_SRCS) $(AUDIO_SRCS)

$(TEST_BIN_DIR)/%: %.c $(ALL_SRCS)
	@mkdir -p $(TEST_BIN_DIR)
	$(CC) $(CFLAGS) -I../$(INC_DIR) -I../$(GEN_DIR) $^ -o $@ $(LIBS)
.PHONY: all clean

all: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do echo "  [RUN] $$t"; $$t; done

$(TEST_BIN_DIR)/%: %.c $(CORE_SRCS)
	@mkdir -p $(TEST_BIN_DIR)
	$(CC) $(CFLAGS) -I../$(INC_DIR) -I../$(GEN_DIR) $^ -o $@ $(LIBS)

clean:
	rm -rf $(TEST_BIN_DIR)